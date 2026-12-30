/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @noflow
 * @format
 */

jest.unmock('../ScrollView');

const ScrollView = require('../ScrollView').default;
const React = require('react');
const {useEffect} = require('react');
const {act, create} = require('react-test-renderer');

function StickyHeader({children}) {
  return children;
}

function createProbe() {
  const mounts = new Map();
  function Probe({id}) {
    useEffect(() => {
      mounts.set(id, (mounts.get(id) ?? 0) + 1);
    }, [id]);
    return null;
  }
  return {Probe, mounts};
}

function stickyIds(root) {
  return root
    .findAllByType(StickyHeader)
    .map(header => header.props.children.props.id);
}

async function render(element) {
  let root;
  await act(() => {
    root = create(element);
  });
  return root;
}

describe('ScrollView sticky headers', () => {
  let consoleError;
  beforeEach(() => {
    consoleError = jest.spyOn(console, 'error').mockImplementation(() => {});
  });
  afterEach(() => {
    const calls = consoleError.mock.calls;
    consoleError.mockRestore();
    // e.g. React's missing key warning
    expect(calls).toEqual([]);
  });

  it('wraps the children at stickyHeaderIndices, counting flattened children', async () => {
    const {Probe} = createProbe();
    const root = await render(
      <ScrollView
        StickyHeaderComponent={StickyHeader}
        stickyHeaderIndices={[0, 3]}>
        <Probe id="header" />
        {null}
        {[<Probe id="a" key="a" />, false, <Probe id="b" key="b" />]}
        <Probe id="footer" />
      </ScrollView>,
    );

    expect(stickyIds(root.root)).toEqual(['header', 'footer']);
  });

  it('wraps sticky children inside iterables', async () => {
    const {Probe} = createProbe();
    const root = await render(
      <ScrollView
        StickyHeaderComponent={StickyHeader}
        stickyHeaderIndices={[1]}>
        {new Set([<Probe id="a" key="a" />, <Probe id="b" key="b" />])}
      </ScrollView>,
    );

    expect(stickyIds(root.root)).toEqual(['b']);
  });

  it('renders and wraps children from a generator', async () => {
    const {Probe} = createProbe();
    function* probes() {
      yield <Probe id="a" key="a" />;
      yield <Probe id="b" key="b" />;
    }
    const root = await render(
      <ScrollView
        StickyHeaderComponent={StickyHeader}
        stickyHeaderIndices={[1]}>
        <Probe id="header" />
        {probes()}
      </ScrollView>,
    );

    expect(stickyIds(root.root)).toEqual(['a']);
    expect(root.root.findAllByType(Probe).map(probe => probe.props.id)).toEqual(
      ['header', 'a', 'b'],
    );
  });

  it('keys a sticky child so it cannot collide with its siblings', async () => {
    const {Probe} = createProbe();
    const root = await render(
      <ScrollView
        StickyHeaderComponent={StickyHeader}
        stickyHeaderIndices={[0]}>
        {[<Probe id="a" key="a" />, <Probe id="b" key=".$a" />]}
      </ScrollView>,
    );

    expect(stickyIds(root.root)).toEqual(['a']);
    expect(root.root.findAllByType(Probe).map(probe => probe.props.id)).toEqual(
      ['a', 'b'],
    );
  });

  it('does not wrap children without stickyHeaderIndices', async () => {
    const {Probe} = createProbe();
    const root = await render(
      <ScrollView StickyHeaderComponent={StickyHeader}>
        <Probe id="a" />
        <Probe id="b" />
      </ScrollView>,
    );

    expect(stickyIds(root.root)).toEqual([]);
  });

  it('does not remount the other children when stickyHeaderIndices becomes non-empty or empty', async () => {
    const {Probe, mounts} = createProbe();
    const ids = ['header', 'a', 'b', 'c'];
    const renderList = stickyHeaderIndices => (
      <ScrollView
        StickyHeaderComponent={StickyHeader}
        stickyHeaderIndices={stickyHeaderIndices}>
        {ids.map(id => (
          <Probe id={id} key={id} />
        ))}
      </ScrollView>
    );

    const root = await render(renderList([]));
    expect(stickyIds(root.root)).toEqual([]);

    await act(() => root.update(renderList([1])));
    expect(stickyIds(root.root)).toEqual(['a']);

    await act(() => root.update(renderList(undefined)));
    expect(stickyIds(root.root)).toEqual([]);

    // Only the child that became and stopped being sticky remounts.
    expect(Object.fromEntries(mounts)).toEqual({header: 1, a: 3, b: 1, c: 1});
  });

  it('does not remount sticky headers when the children before them change', async () => {
    const {Probe, mounts} = createProbe();
    const renderList = ids => (
      <ScrollView
        StickyHeaderComponent={StickyHeader}
        stickyHeaderIndices={[ids.indexOf('sticky')]}>
        {ids.map(id => (
          <Probe id={id} key={id} />
        ))}
      </ScrollView>
    );

    const root = await render(renderList(['a', 'sticky', 'b']));
    await act(() => root.update(renderList(['new', 'a', 'sticky', 'b'])));

    expect(stickyIds(root.root)).toEqual(['sticky']);
    expect(Object.fromEntries(mounts)).toEqual({
      a: 1,
      sticky: 1,
      b: 1,
      new: 1,
    });
  });
});
