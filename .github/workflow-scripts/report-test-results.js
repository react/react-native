/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @noflow
 * @format
 */

function runUrl(context, attempt) {
  return `${context.serverUrl}/${context.repo.owner}/${context.repo.repo}/actions/runs/${context.runId}/attempts/${attempt}`;
}

async function recordJobFailure({
  github,
  context,
  core,
  steps,
  flavor,
  runnerName,
  attempt,
  jobStatus,
}) {
  const failedSteps = Object.entries(steps)
    .filter(
      ([id, step]) =>
        ['failure', 'cancelled'].includes(step.outcome) &&
        (id === 'run-tests' || step.conclusion !== 'success'),
    )
    .map(([id]) => id);
  if (failedSteps.length === 0 && jobStatus === 'success') {
    return;
  }
  if (failedSteps.length === 0) {
    failedSteps.push(`job ${jobStatus}`);
  }

  core.setOutput('status', 'failure');
  let name = `${context.job}${flavor ? ` (${flavor})` : ''}`;
  let url = runUrl(context, attempt);
  try {
    const jobs = await github.paginate(
      github.rest.actions.listJobsForWorkflowRunAttempt,
      {
        ...context.repo,
        run_id: context.runId,
        attempt_number: attempt,
        per_page: 100,
      },
    );
    const matchingJobs = jobs.filter(
      job =>
        job.runner_name === runnerName &&
        job.status === 'in_progress' &&
        (job.name === name || job.name.endsWith(` / ${name}`)),
    );
    if (matchingJobs.length === 1) {
      name = matchingJobs[0].name;
      url = matchingJobs[0].html_url;
      const failedJobSteps = matchingJobs[0].steps
        ?.filter(step => ['failure', 'cancelled'].includes(step.conclusion))
        .map(step => step.name);
      if (failedJobSteps?.length > 0) {
        failedSteps.splice(0, failedSteps.length, ...failedJobSteps);
      }
    } else {
      core.warning(`Could not uniquely identify ${name}; linking to the run.`);
    }
  } catch (error) {
    core.warning(`Could not look up the failing job: ${error.message}`);
  }

  const failure = {name, url, steps: failedSteps};
  core.setOutput(
    flavor ? `failure-${flavor.toLowerCase()}` : 'failure',
    JSON.stringify(failure),
  );
  return failure;
}

// Report in the job that ran the tests. Matrix legs write separate result
// outputs, which the reusable workflow can combine without a reporting job.
async function reportJobResult({
  passed,
  failOnError,
  flavors,
  previousResults,
  expectedFlavors = ['Debug', 'Release'],
  ...args
}) {
  const missingPasses =
    failOnError && flavors
      ? expectedFlavors.filter(
          flavor =>
            !flavors.includes(flavor) && previousResults?.[flavor] !== 'passed',
        )
      : [];
  if (missingPasses.length > 0) {
    args.core.setFailed(
      `Final attempt omitted ${missingPasses.join(', ')} without a previous pass`,
    );
  }
  const failure = await recordJobFailure(args);
  const successful =
    passed &&
    missingPasses.length === 0 &&
    args.jobStatus === 'success' &&
    !failure;
  const status = successful ? 'success' : 'failure';
  await reportTestResults({
    context: args.context,
    // Publish the successful result only after writing diagnostics succeeds.
    core: {...args.core, setOutput: () => {}},
    needs: {
      [args.context.job]: {
        result: args.jobStatus,
        outputs: {
          status,
          ...(failure ? {failure: JSON.stringify(failure)} : {}),
        },
      },
    },
    failOnError,
    attempt: args.attempt,
    successMessage:
      'Test steps passed. Final job status and logs are shown in Actions.',
  });
  args.core.setOutput('status', status);
  if (args.flavor) {
    args.core.setOutput(
      `${args.flavor.toLowerCase()}-result`,
      successful ? 'passed' : 'failed',
    );
  }
}

function escapeMarkdown(text) {
  return text.replace(/[\\`*_[\]<>\n\r]/g, character =>
    character === '\n' || character === '\r' ? ' ' : `\\${character}`,
  );
}

async function reportTestResults({
  context,
  core,
  needs,
  failOnError,
  attempt,
  successMessage = 'All dependent jobs passed.',
}) {
  const failures = [];
  const fallbackUrl = runUrl(context, attempt);
  for (const [name, job] of Object.entries(needs)) {
    const jobFailures = Object.entries(job.outputs ?? {})
      .filter(([key, value]) => key.startsWith('failure') && value)
      .map(([, value]) => JSON.parse(value));
    failures.push(...jobFailures);
    if (
      job.result !== 'success' ||
      (jobFailures.length === 0 && job.outputs?.status === 'failure')
    ) {
      failures.push({
        name,
        url: fallbackUrl,
        steps: [job.result === 'success' ? 'run-tests' : `job ${job.result}`],
      });
    }
  }

  const status = failures.length > 0 ? 'failure' : 'success';
  core.setOutput('status', status);
  const summary = [
    '## Test job results',
    '',
    failures.length === 0 ? successMessage : 'The following jobs failed:',
    '',
    ...failures.map(
      failure =>
        `- [${escapeMarkdown(failure.name)}](${failure.url}): ${failure.steps.map(escapeMarkdown).join(', ')}`,
    ),
    '',
  ].join('\n');
  await core.summary.addRaw(summary).write();

  if (failures.length > 0) {
    const message = failures
      .map(
        failure =>
          `${failure.name}: ${failure.steps.join(', ')}. Logs: ${failure.url}`,
      )
      .join('\n');
    if (failOnError) {
      core.setFailed(message);
    } else {
      core.warning(message);
    }
  }
}

// The existing terminal gate sees losses and post-job failures after inline reporting.
async function reportFinalAttemptResults({needs, ...args}) {
  const finalAttempts = new Map();
  for (const [name, job] of Object.entries(needs)) {
    const match =
      /^(test_e2e_(?:ios|android)_(?:rntester|templateapp)|build_ios_templateapp|run_fantom_tests)(?:_retry_([12]))?$/.exec(
        name,
      );
    if (!match || job.result === 'skipped') continue;
    const number = Number(match[2] || 0);
    if (
      !finalAttempts.has(match[1]) ||
      finalAttempts.get(match[1]).number < number
    ) {
      finalAttempts.set(match[1], {name, job, number});
    }
  }
  if (finalAttempts.size === 0) return;
  await reportTestResults({
    ...args,
    needs: Object.fromEntries(
      [...finalAttempts.values()].map(({name, job}) => [name, job]),
    ),
    failOnError: false,
  });
}

module.exports = {
  recordJobFailure,
  reportJobResult,
  reportTestResults,
  reportFinalAttemptResults,
};
