/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

'use strict';

const {URLSearchParams} = require('../URLSearchParams');

describe('URLSearchParams', () => {
  it('keeps equals signs in values after the first one', () => {
    const params = new URLSearchParams('token=abc==&sig=a=b=c&empty=');
    expect(params.get('token')).toBe('abc==');
    expect(params.get('sig')).toBe('a=b=c');
    expect(params.get('empty')).toBe('');
    expect(params.toString()).toBe('token=abc%3D%3D&sig=a%3Db%3Dc&empty=');
  });

  it('treats a key without equals sign as an empty value', () => {
    const params = new URLSearchParams('flag&mode=on');
    expect(params.has('flag')).toBe(true);
    expect(params.get('flag')).toBe('');
    expect(params.toString()).toBe('flag=&mode=on');
  });

  it('reports size as the number of name-value pairs', () => {
    const params = new URLSearchParams('a=1&a=2&b=3');
    expect(params.size).toBe(3);
    expect(params.getAll('a')).toEqual(['1', '2']);

    params.append('a', '4');
    expect(params.size).toBe(4);

    params.set('a', 'only');
    expect(params.size).toBe(2);

    params.delete('a');
    expect(params.size).toBe(1);
  });

  it('percent-encodes keys and values in toString', () => {
    const params = new URLSearchParams([
      ['token', 'abc=='],
      ['flag', ''],
      ['a', '1'],
      ['a', '2'],
    ]);
    expect(params.toString()).toBe('token=abc%3D%3D&flag=&a=1&a=2');

    const encoded = new URLSearchParams('q=a+b%20c&sym=%26%3D&k%20y=v');
    expect(encoded.get('q')).toBe('a b c');
    expect(encoded.get('sym')).toBe('&=');
    expect(encoded.get('k y')).toBe('v');
    expect(encoded.toString()).toBe('q=a+b+c&sym=%26%3D&k+y=v');
  });

  it('parses the issue reproducer as expected', () => {
    const params = new URLSearchParams('token=abc==&flag&a=1&a=2');
    expect(params.get('token')).toBe('abc==');
    expect(params.get('flag')).toBe('');
    expect(params.toString()).toBe('token=abc%3D%3D&flag=&a=1&a=2');
    expect(params.size).toBe(4);
  });

  it('preserves sequence and record constructor behavior', () => {
    const fromSequence = new URLSearchParams([
      ['key1', 'value1'],
      ['key1', 'value2'],
      ['key2', 'value3'],
    ]);
    expect(fromSequence.size).toBe(3);
    expect(fromSequence.getAll('key1')).toEqual(['value1', 'value2']);
    expect(fromSequence.get('key2')).toBe('value3');
    expect(Array.from(fromSequence.entries())).toEqual([
      ['key1', 'value1'],
      ['key1', 'value2'],
      ['key2', 'value3'],
    ]);

    const fromRecord = new URLSearchParams({user: 'john', active: 'true'});
    expect(fromRecord.size).toBe(2);
    expect(fromRecord.get('user')).toBe('john');
    expect(fromRecord.get('active')).toBe('true');

    const empty = new URLSearchParams('');
    expect(empty.size).toBe(0);
    expect(empty.toString()).toBe('');
  });

  it('keeps leading question mark and control parsing behavior', () => {
    const withQuestionMark = new URLSearchParams('?a=1&flag&b=2');
    expect(withQuestionMark.get('a')).toBe('1');
    expect(withQuestionMark.get('flag')).toBe('');
    expect(withQuestionMark.get('b')).toBe('2');
    expect(withQuestionMark.size).toBe(3);

    const withEmptyPairs = new URLSearchParams('a=1&&b=2&');
    expect(withEmptyPairs.size).toBe(2);
    expect(withEmptyPairs.toString()).toBe('a=1&b=2');
  });
});
