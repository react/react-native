// Asks scripts/e2e/fast-refresh/edit-server.js to apply the edit named by
// EDIT to the Fast Refresh fixture. Runs in Maestro's script engine, on the
// host. Keep the port in sync with the server's PORT.
const response = http.post(`http://localhost:8095/${EDIT}`, {body: ''});
if (!response.ok) {
  throw new Error(
    `Fast Refresh edit '${EDIT}' failed (${response.status}): ${response.body}`,
  );
}
