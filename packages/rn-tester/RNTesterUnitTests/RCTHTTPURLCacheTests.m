/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <XCTest/XCTest.h>

#import <React/RCTHTTPRequestHandler.h>

static const NSUInteger MB = 1024 * 1024;

@interface RCTHTTPURLCacheTests : XCTestCase
@end

@implementation RCTHTTPURLCacheTests {
  NSURL *_directoryURL;
}

- (void)setUp
{
  [super setUp];
  _directoryURL = [NSFileManager.defaultManager.temporaryDirectory URLByAppendingPathComponent:[NSUUID UUID].UUIDString
                                                                                   isDirectory:YES];
}

- (void)tearDown
{
  [NSFileManager.defaultManager removeItemAtURL:_directoryURL error:nil];
  [super tearDown];
}

- (NSURLCache *)sharedCacheWithMemory:(NSUInteger)memory disk:(NSUInteger)disk
{
  return [[NSURLCache alloc] initWithMemoryCapacity:memory diskCapacity:disk directoryURL:nil];
}

- (void)testDefaultSharedCacheGetsLargerDiskCache
{
  NSURLCache *shared = [self sharedCacheWithMemory:512000 disk:10000000];

  NSURLCache *cache = RCTCreateHTTPURLCache(shared, 100 * MB, _directoryURL);

  XCTAssertNotEqual(cache, shared);
  XCTAssertEqual(cache.diskCapacity, 100 * MB);
  // Only the disk grows; memory stays as the shared cache has it.
  XCTAssertEqual(cache.memoryCapacity, 512000u);
}

- (void)testZeroKeepsSharedCache
{
  NSURLCache *shared = [self sharedCacheWithMemory:512000 disk:10000000];

  XCTAssertEqual(RCTCreateHTTPURLCache(shared, 0, _directoryURL), shared);
}

- (void)testSharedCacheWithoutDiskIsKept
{
  // An app that turned the disk cache off keeps it off.
  NSURLCache *shared = [self sharedCacheWithMemory:512000 disk:0];

  XCTAssertEqual(RCTCreateHTTPURLCache(shared, 100 * MB, _directoryURL), shared);
}

- (void)testSharedCacheSizedByTheAppIsKept
{
  NSURLCache *equal = [self sharedCacheWithMemory:512000 disk:100 * MB];
  NSURLCache *larger = [self sharedCacheWithMemory:512000 disk:200 * MB];

  XCTAssertEqual(RCTCreateHTTPURLCache(equal, 100 * MB, _directoryURL), equal);
  XCTAssertEqual(RCTCreateHTTPURLCache(larger, 100 * MB, _directoryURL), larger);
}
@end
