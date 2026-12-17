/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <XCTest/XCTest.h>

#import <React/RCTArrayBuffer.h>
#import <React/RCTBlobManager.h>
#import <React/RCTMockDef.h>

RCT_MOCK_REF(RCTBlobManager, dispatch_async);

@interface RCTBlobManager (NativeBlobModuleSpec)

- (NSNumber *)createFromPartsWithBuffer:(NSArray<NSDictionary<NSString *, id> *> *)parts
                                 buffer:(RCTArrayBuffer *)buffer
                                 withId:(NSString *)blobId;

- (RCTArrayBuffer *)getArrayBuffer:(NSString *)blobId offset:(double)offset size:(double)size;

@end

@interface RCTBlobManagerTests : XCTestCase

@end

@implementation RCTBlobManagerTests {
  RCTBlobManager *_module;
  NSMutableData *_data;
  NSString *_blobId;
}

- (void)setUp
{
  [super setUp];

  _module = [RCTBlobManager new];
  [_module initialize];
  NSInteger size = 120;
  _data = [NSMutableData dataWithCapacity:size];
  for (NSInteger i = 0; i < size / 4; i++) {
    uint32_t randomBits = arc4random();
    [_data appendBytes:(void *)&randomBits length:4];
  }
  _blobId = [NSUUID UUID].UUIDString;
  [_module store:_data withId:_blobId];
}

- (void)testResolve
{
  XCTAssertTrue([_data isEqualToData:[_module resolve:_blobId offset:0 size:_data.length]]);
  NSData *rangeData = [_data subdataWithRange:NSMakeRange(30, _data.length - 30)];
  XCTAssertTrue([rangeData isEqualToData:[_module resolve:_blobId offset:30 size:_data.length - 30]]);
}

- (void)testResolveMap
{
  NSDictionary<NSString *, id> *map = @{
    @"blobId" : _blobId,
    @"size" : @(_data.length),
    @"offset" : @0,
  };
  XCTAssertTrue([_data isEqualToData:[_module resolve:map]]);
}

- (void)testResolveURL
{
  NSURLComponents *components = [NSURLComponents new];
  [components setPath:_blobId];
  [components setQuery:[NSString stringWithFormat:@"offset=0&size=%lu", (unsigned long)_data.length]];
  XCTAssertTrue([_data isEqualToData:[_module resolveURL:[components URL]]]);
}

- (void)testRemove
{
  XCTAssertNotNil([_module resolve:_blobId offset:0 size:_data.length]);
  [_module remove:_blobId];
  XCTAssertNil([_module resolve:_blobId offset:0 size:_data.length]);
}

static void dispatch_async_mock([[maybe_unused]] dispatch_queue_t queue, dispatch_block_t block)
{
  if (block) {
    block();
  }
}

- (void)testCreateFromParts
{
  RCT_MOCK_SET(RCTBlobManager, dispatch_async, dispatch_async_mock);

  NSDictionary<NSString *, id> *blobData = @{
    @"blobId" : _blobId,
    @"offset" : @0,
    @"size" : @(_data.length),
  };
  NSDictionary<NSString *, id> *blob = @{
    @"data" : blobData,
    @"type" : @"blob",
  };
  NSString *stringData = @"i \u2665 dogs";
  NSDictionary<NSString *, id> *string = @{
    @"data" : stringData,
    @"type" : @"string",
  };
  NSString *resultId = [NSUUID UUID].UUIDString;
  NSArray<id> *parts = @[ blob, string ];

  [_module createFromParts:parts withId:resultId];

  NSMutableData *expectedData = [NSMutableData new];
  [expectedData appendData:_data];
  [expectedData appendData:[stringData dataUsingEncoding:NSUTF8StringEncoding]];

  NSData *result = [_module resolve:resultId offset:0 size:expectedData.length];

  XCTAssertTrue([expectedData isEqualToData:result]);

  RCT_MOCK_RESET(RCTBlobManager, dispatch_async);
}

- (void)testCreateFromPartsWithBuffer
{
  const uint8_t bytes[] = {10, 20, 30, 40, 50};
  RCTArrayBuffer *buffer = [RCTArrayBuffer arrayBufferWithCopiedBytes:bytes length:sizeof(bytes)];
  NSString *stringData = @"caf\u00e9 \U0001F63A";
  NSArray<NSDictionary<NSString *, id> *> *parts = @[
    @{@"type" : @"buffer", @"offset" : @3, @"size" : @2},
    @{@"type" : @"string", @"data" : stringData},
    @{@"type" : @"blob", @"data" : @{@"blobId" : _blobId, @"offset" : @4, @"size" : @8}},
    @{@"type" : @"buffer", @"offset" : @0, @"size" : @1},
    @{@"type" : @"buffer", @"offset" : @5, @"size" : @0},
  ];
  NSString *resultId = [NSUUID UUID].UUIDString;

  NSNumber *size = [_module createFromPartsWithBuffer:parts buffer:buffer withId:resultId];
  memset(buffer.mutableBytes, 0, buffer.length);

  NSMutableData *expectedData = [NSMutableData new];
  [expectedData appendBytes:bytes + 3 length:2];
  [expectedData appendData:[stringData dataUsingEncoding:NSUTF8StringEncoding]];
  [expectedData appendData:[_data subdataWithRange:NSMakeRange(4, 8)]];
  [expectedData appendBytes:bytes length:1];

  XCTAssertEqualObjects(size, @(expectedData.length));
  XCTAssertEqualObjects([_module resolve:resultId offset:0 size:-1], expectedData);
}

- (void)testCreateFromPartsWithBufferStoresEmptyBlob
{
  RCTArrayBuffer *empty = [RCTArrayBuffer arrayBufferWithLength:0];
  NSString *noPartsId = [NSUUID UUID].UUIDString;
  NSString *emptyPartsId = [NSUUID UUID].UUIDString;
  NSArray<NSDictionary<NSString *, id> *> *emptyParts = @[
    @{@"type" : @"buffer", @"offset" : @0, @"size" : @0},
    @{@"type" : @"string", @"data" : @""},
    @{@"type" : @"blob", @"data" : @{@"blobId" : _blobId, @"offset" : @(_data.length), @"size" : @0}},
  ];

  XCTAssertEqualObjects([_module createFromPartsWithBuffer:@[] buffer:empty withId:noPartsId], @0);
  XCTAssertEqualObjects([_module resolve:noPartsId offset:0 size:-1], [NSData data]);
  XCTAssertEqualObjects([_module createFromPartsWithBuffer:emptyParts buffer:empty withId:emptyPartsId], @0);
  XCTAssertEqualObjects([_module resolve:emptyPartsId offset:0 size:-1], [NSData data]);
}

- (void)testCreateFromPartsWithBufferRejectsInvalidParts
{
  RCTArrayBuffer *buffer = [RCTArrayBuffer arrayBufferWithLength:4];
  NSArray<NSDictionary<NSString *, id> *> *invalidParts = @[
    @{@"type" : @"buffer", @"offset" : @2, @"size" : @3},
    @{@"type" : @"buffer", @"offset" : @5, @"size" : @0},
    @{@"type" : @"buffer", @"offset" : @-1, @"size" : @1},
    @{@"type" : @"buffer", @"offset" : @0, @"size" : @-1},
    @{@"type" : @"buffer", @"offset" : @0.5, @"size" : @1},
    @{@"type" : @"buffer", @"offset" : @0, @"size" : @1.5},
    @{@"type" : @"buffer", @"offset" : @(NAN), @"size" : @1},
    @{@"type" : @"buffer", @"offset" : @0, @"size" : @(INFINITY)},
    @{@"type" : @"buffer", @"offset" : @1e300, @"size" : @1},
    @{@"type" : @"buffer", @"offset" : @0},
    @{@"type" : @"buffer", @"size" : @1},
    @{@"type" : @"buffer", @"offset" : @"0", @"size" : @1},
    @{@"type" : @"blob", @"data" : @{@"blobId" : @"missing", @"offset" : @0, @"size" : @1}},
    @{@"type" : @"blob", @"data" : @{@"blobId" : _blobId, @"offset" : @1, @"size" : @(_data.length)}},
    @{@"type" : @"blob", @"data" : @{@"blobId" : _blobId, @"offset" : @0, @"size" : @-1}},
    @{@"type" : @"blob", @"data" : @{@"blobId" : _blobId, @"offset" : @0.5, @"size" : @1}},
    @{@"type" : @"blob", @"data" : @{@"blobId" : _blobId, @"offset" : @(NAN), @"size" : @1}},
    @{@"type" : @"blob", @"data" : @{@"blobId" : _blobId, @"offset" : @0}},
    @{@"type" : @"blob", @"data" : @{@"blobId" : _blobId, @"size" : @1}},
    @{@"type" : @"blob", @"data" : @{@"offset" : @0, @"size" : @1}},
    @{@"type" : @"blob"},
    @{@"type" : @"unknown"},
  ];

  for (NSDictionary<NSString *, id> *part in invalidParts) {
    NSString *resultId = [NSUUID UUID].UUIDString;
    NSArray<NSDictionary<NSString *, id> *> *parts = @[ @{@"type" : @"string", @"data" : @"a"}, part ];
    XCTAssertThrows([_module createFromPartsWithBuffer:parts buffer:buffer withId:resultId], @"%@", part);
    XCTAssertNil([_module resolve:resultId offset:0 size:-1]);
  }
}

- (void)testGetArrayBuffer
{
  NSData *original = [_data copy];

  RCTArrayBuffer *whole = [_module getArrayBuffer:_blobId offset:0 size:original.length];
  XCTAssertEqualObjects([NSData dataWithBytes:whole.mutableBytes length:whole.length], original);

  RCTArrayBuffer *range = [_module getArrayBuffer:_blobId offset:30 size:50];
  XCTAssertEqualObjects(
      [NSData dataWithBytes:range.mutableBytes length:range.length], [original subdataWithRange:NSMakeRange(30, 50)]);

  memset(whole.mutableBytes, 0, whole.length);
  memset(range.mutableBytes, 0, range.length);
  XCTAssertEqualObjects([_module resolve:_blobId offset:0 size:-1], original);

  RCTArrayBuffer *emptyAtEnd = [_module getArrayBuffer:_blobId offset:original.length size:0];
  XCTAssertNotNil(emptyAtEnd);
  XCTAssertEqual(emptyAtEnd.length, 0UL);

  XCTAssertNil([_module getArrayBuffer:@"missing" offset:0 size:1]);
  XCTAssertNil([_module getArrayBuffer:@"missing" offset:0 size:0]);
  XCTAssertNil([_module getArrayBuffer:_blobId offset:1 size:original.length]);
  XCTAssertNil([_module getArrayBuffer:_blobId offset:original.length + 1 size:0]);
  XCTAssertNil([_module getArrayBuffer:_blobId offset:-1 size:1]);
  XCTAssertNil([_module getArrayBuffer:_blobId offset:0 size:-1]);
  XCTAssertNil([_module getArrayBuffer:_blobId offset:NAN size:1]);
  XCTAssertNil([_module getArrayBuffer:_blobId offset:0.5 size:1]);
  XCTAssertNil([_module getArrayBuffer:_blobId offset:0 size:1.5]);
  XCTAssertNil([_module getArrayBuffer:_blobId offset:INFINITY size:0]);
  XCTAssertNil([_module getArrayBuffer:_blobId offset:0 size:1e300]);
}

@end
