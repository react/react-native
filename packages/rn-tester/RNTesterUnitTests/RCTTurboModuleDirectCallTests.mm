/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <XCTest/XCTest.h>

#import <React/RCTArrayBuffer.h>
#import <React/RCTBridgeModule.h>
#import <React/RCTCxxConvert.h>
#import <React/RCTManagedPointer.h>
#import <ReactCommon/RCTTurboModule.h>
#import <ReactCommon/TestCallInvoker.h>
#import <hermes/hermes.h>

#import <array>
#import <memory>
#import <string>

using namespace facebook;
using namespace facebook::react;

namespace facebook::react {

// Turns direct calls on or off for one module, as enableObjCTurboModuleDirectSyncCallsIOS does for all of them.
class ObjCTurboModuleTestFixtureInternal {
 public:
  static void setAllowsDirectSyncCalls(ObjCTurboModule &module, bool allowed)
  {
    module.allowsDirectSyncCalls_ = allowed;
  }
};

} // namespace facebook::react

namespace {

// Other architectures, such as the x86_64 simulator, call every method through an NSInvocation.
#if defined(__arm64__)
constexpr BOOL kDirectCallsSupported = YES;
#else
constexpr BOOL kDirectCallsSupported = NO;
#endif

struct RCTTestDirectCallSize {
  double width;
  explicit RCTTestDirectCallSize(NSDictionary *json) : width([json[@"width"] doubleValue]) {}
};

class ImmediateNativeMethodCallInvoker final : public NativeMethodCallInvoker {
 public:
  void invokeAsync(const std::string &, NativeMethodCallFunc &&func) noexcept override
  {
    func();
  }

  void invokeSync(const std::string &, NativeMethodCallFunc &&func) override
  {
    syncCallCount++;
    func();
  }

  int syncCallCount{0};
};

// Stands in for a codegen'd spec: registers the RCTCxxConvert selector of a struct argument.
class TestDirectCallTurboModule : public ObjCTurboModule {
 public:
  TestDirectCallTurboModule(const InitParams &params, bool directSyncCalls) : ObjCTurboModule(params)
  {
    ObjCTurboModuleTestFixtureInternal::setAllowsDirectSyncCalls(*this, directSyncCalls);
    methodMap_["widthOfSize"] = MethodMetadata{1, nullptr};
    setMethodArgConversionSelector(@"widthOfSize", 0, @"RCTTestDirectCallSize:");
  }
};

} // namespace

@interface RCTCxxConvert (RCTTurboModuleDirectCallTests)
+ (RCTManagedPointer *)RCTTestDirectCallSize:(id)json;
@end

@implementation RCTCxxConvert (RCTTurboModuleDirectCallTests)
+ (RCTManagedPointer *)RCTTestDirectCallSize:(id)json
{
  return facebook::react::managedPointer<RCTTestDirectCallSize>(json);
}
@end

@interface RCTTestDirectCallModule : NSObject <RCTBridgeModule>
// Whether the last method call came through an NSInvocation.
@property (nonatomic, assign) BOOL lastCallUsedInvocation;
// Called by countDown: to call back into the module, as JS code a method runs could.
@property (nonatomic, copy) double (^reenter)(double);
@end

@implementation RCTTestDirectCallModule

RCT_EXPORT_MODULE()

- (void)recordCaller
{
  // Frame 0 is this method, frame 1 the module method, and frame 2 what called it. XCTest runs the test itself
  // through an NSInvocation, so only that frame tells the call paths apart.
  NSArray<NSString *> *stack = [NSThread callStackSymbols];
  NSString *caller = stack.count > 2 ? stack[2] : @"";
  self.lastCallUsedInvocation = [caller containsString:@"__invoking___"] || [caller containsString:@"NSInvocation"];
}

- (NSNumber *)combineNumber:(double)number integer:(NSInteger)integer add:(BOOL)add
{
  [self recordCaller];
  return @(add ? number + integer : number - integer);
}

- (id)echo:(id)value
{
  [self recordCaller];
  return value ?: @"<nil>";
}

- (NSString *)interleaveObject:(NSString *)a
                        number:(double)n1
                        object:(NSString *)b
                        number:(double)n2
                        object:(NSString *)c
                        number:(double)n3
                        object:(NSString *)d
                        number:(double)n4
                        number:(double)n5
                        number:(double)n6
                        number:(double)n7
                        number:(double)n8
{
  [self recordCaller];
  return [NSString stringWithFormat:@"%@%@%@%@|%g,%g,%g,%g,%g,%g,%g,%g", a, b, c, d, n1, n2, n3, n4, n5, n6, n7, n8];
}

- (NSString *)joinA:(NSString *)a b:(NSString *)b c:(NSString *)c d:(NSString *)d e:(NSString *)e f:(NSString *)f
{
  [self recordCaller];
  return [@[ a, b, c, d, e, f ] componentsJoinedByString:@""];
}

- (NSString *)joinA:(NSString *)a
                  b:(NSString *)b
                  c:(NSString *)c
                  d:(NSString *)d
                  e:(NSString *)e
                  f:(NSString *)f
                  g:(NSString *)g
{
  [self recordCaller];
  return [@[ a, b, c, d, e, f, g ] componentsJoinedByString:@""];
}

- (NSString *)sixObjects:(NSString *)a
                      n1:(double)n1
                       b:(NSString *)b
                      n2:(double)n2
                       c:(NSString *)c
                      n3:(double)n3
                       d:(NSString *)d
                      n4:(double)n4
                       e:(NSString *)e
                      n5:(double)n5
                       f:(NSString *)f
                      n6:(double)n6
                      n7:(double)n7
                      n8:(double)n8
{
  [self recordCaller];
  return [NSString
      stringWithFormat:@"%@%@%@%@%@%@|%g,%g,%g,%g,%g,%g,%g,%g", a, b, c, d, e, f, n1, n2, n3, n4, n5, n6, n7, n8];
}

- (NSNumber *)nineNumbers:(double)n1
                       n2:(double)n2
                       n3:(double)n3
                       n4:(double)n4
                       n5:(double)n5
                       n6:(double)n6
                       n7:(double)n7
                       n8:(double)n8
                       n9:(double)n9
{
  [self recordCaller];
  return @(n1 + n2 + n3 + n4 + n5 + n6 + n7 + n8 + n9);
}

- (NSNumber *)halve:(float)value
{
  [self recordCaller];
  return @(value / 2);
}

- (NSNumber *)widthOfSize:(RCTTestDirectCallSize &)size
{
  [self recordCaller];
  return @(size.width);
}

- (NSNumber *)aliasArrayBuffer:(RCTArrayBuffer *)buffer
{
  [self recordCaller];
  static_cast<uint8_t *>(buffer.mutableBytes)[0] = 42;
  return @(buffer.isOwningBytes);
}

- (NSNumber *)countDown:(double)count
{
  [self recordCaller];
  return @(count <= 0 ? 0 : self.reenter(count - 1) + 1);
}

- (NSNumber *)callBack:(RCTResponseSenderBlock)callback
{
  [self recordCaller];
  callback(@[ @"called back" ]);
  return @YES;
}

- (NSDictionary *)returnNil
{
  [self recordCaller];
  return nil;
}

- (NSDictionary *)throwException
{
  [self recordCaller];
  @throw [NSException exceptionWithName:@"TestException" reason:@"Intentional exception" userInfo:nil];
}

RCT_EXPORT_SYNCHRONOUS_TYPED_METHOD(NSString *, absoluteStringOfURL : (NSURL *)url)
{
  [self recordCaller];
  return [url isKindOfClass:[NSURL class]] ? url.absoluteString : @"not converted";
}

@end

@interface RCTTurboModuleDirectCallTests : XCTestCase
- (jsi::Runtime &)runtime;
- (TestDirectCallTurboModule &)module;
@end

template <typename... Args>
static jsi::Value invokeMethod(
    RCTTurboModuleDirectCallTests *test,
    TurboModuleMethodValueKind returnType,
    const char *methodName,
    SEL selector,
    Args &&...args)
{
  std::array<jsi::Value, sizeof...(Args)> values{jsi::Value(std::forward<Args>(args))...};
  return [test module].invokeObjCMethod([test runtime], returnType, methodName, selector, values.data(), values.size());
}

@implementation RCTTurboModuleDirectCallTests {
  std::shared_ptr<jsi::Runtime> _runtime;
  std::shared_ptr<ImmediateNativeMethodCallInvoker> _nativeInvoker;
  std::shared_ptr<TestCallInvoker> _jsInvoker;
  RCTTestDirectCallModule *_instance;
  std::unique_ptr<TestDirectCallTurboModule> _module;
}

- (jsi::Runtime &)runtime
{
  return *_runtime;
}

- (TestDirectCallTurboModule &)module
{
  return *_module;
}

- (void)setUpModuleWithDirectSyncCalls:(BOOL)enabled
{
  _runtime = facebook::hermes::makeHermesRuntime();
  _nativeInvoker = std::make_shared<ImmediateNativeMethodCallInvoker>();
  _jsInvoker = std::make_shared<TestCallInvoker>(*_runtime);
  _instance = [RCTTestDirectCallModule new];
  _module = std::make_unique<TestDirectCallTurboModule>(
      ObjCTurboModule::InitParams{
          .moduleName = "TestDirectCallModule",
          .instance = _instance,
          .jsInvoker = _jsInvoker,
          .nativeMethodCallInvoker = _nativeInvoker,
          .isSyncModule = false,
      },
      enabled);
}

- (void)tearDown
{
  _module.reset();
  _jsInvoker.reset();
  _runtime.reset();
  [super tearDown];
}

- (jsi::Value)eval:(const char *)code
{
  return _runtime->global().getPropertyAsFunction(*_runtime, "eval").call(*_runtime, code);
}

- (jsi::Value)string:(const char *)value
{
  return jsi::String::createFromUtf8(*_runtime, value);
}

// Runs `test`, which makes one call, with direct calls on and off. `directly` says whether the call is expected to
// skip the NSInvocation when direct calls are on. Each call is made twice: the first builds the method's plan and the
// second reuses it.
- (void)inBothModesExpectingDirectCall:(BOOL)directly test:(void (^)(void))test
{
  for (BOOL enabled : {NO, YES}) {
    [self setUpModuleWithDirectSyncCalls:enabled];
    for (int call = 0; call < 2; call++) {
      test();
      XCTAssertEqual(
          _instance.lastCallUsedInvocation,
          !(enabled && directly && kDirectCallsSupported),
          @"Unexpected call path with direct sync calls %@",
          enabled ? @"on" : @"off");
    }
    XCTAssertEqual(_nativeInvoker->syncCallCount, 2, @"Sync calls must go through the native method call invoker");
  }
}

- (void)testScalarArguments
{
  [self inBothModesExpectingDirectCall:YES
                                  test:^{
                                    auto result = invokeMethod(
                                        self,
                                        NumberKind,
                                        "combineNumber",
                                        @selector(combineNumber:integer:add:),
                                        jsi::Value(1.5),
                                        jsi::Value(2),
                                        jsi::Value(true));
                                    XCTAssertEqual(result.getNumber(), 3.5);
                                  }];
}

- (void)testOmittedArgumentsAreZero
{
  [self inBothModesExpectingDirectCall:YES
                                  test:^{
                                    auto result = invokeMethod(
                                        self,
                                        NumberKind,
                                        "combineNumber",
                                        @selector(combineNumber:integer:add:),
                                        jsi::Value(1.5));
                                    XCTAssertEqual(result.getNumber(), 1.5);
                                  }];
}

- (void)testObjectArguments
{
  [self inBothModesExpectingDirectCall:YES
                                  test:^{
                                    auto result = invokeMethod(
                                        self,
                                        ObjectKind,
                                        "echo",
                                        @selector(echo:),
                                        [self eval:"({a: 1, b: ['two', true], c: {d: 'e'}})"]);
                                    auto json = self->_runtime->global()
                                                    .getPropertyAsObject(*self->_runtime, "JSON")
                                                    .getPropertyAsFunction(*self->_runtime, "stringify")
                                                    .call(*self->_runtime, result)
                                                    .getString(*self->_runtime)
                                                    .utf8(*self->_runtime);
                                    XCTAssertEqual(json, R"({"a":1,"b":["two",true],"c":{"d":"e"}})");
                                  }];
}

- (void)testNumberAndBooleanPassedForAnObject
{
  [self inBothModesExpectingDirectCall:YES
                                  test:^{
                                    auto result =
                                        invokeMethod(self, NumberKind, "echo", @selector(echo:), jsi::Value(7));
                                    XCTAssertEqual(result.getNumber(), 7);
                                  }];
  [self inBothModesExpectingDirectCall:YES
                                  test:^{
                                    auto result =
                                        invokeMethod(self, BooleanKind, "echo", @selector(echo:), jsi::Value(true));
                                    XCTAssertTrue(result.getBool());
                                  }];
}

- (void)testNullAndUndefinedObjectArgumentsAreNil
{
  for (bool useUndefined : {false, true}) {
    [self inBothModesExpectingDirectCall:YES
                                    test:^{
                                      auto result = invokeMethod(
                                          self,
                                          StringKind,
                                          "echo",
                                          @selector(echo:),
                                          useUndefined ? jsi::Value::undefined() : jsi::Value::null());
                                      XCTAssertEqual(result.getString(*self->_runtime).utf8(*self->_runtime), "<nil>");
                                    }];
  }
}

- (void)testInterleavedArguments
{
  // Objects and numbers interleaved: each still reaches its own register, though the call passes the objects first.
  [self inBothModesExpectingDirectCall:YES
                                  test:^{
                                    auto result = invokeMethod(
                                        self,
                                        StringKind,
                                        "interleaveObject",
                                        @selector
                                        (interleaveObject:
                                                   number:object:number:object:number:object:number:number:number:number
                                                         :number:),
                                        [self string:"a"],
                                        jsi::Value(1),
                                        [self string:"b"],
                                        jsi::Value(2),
                                        [self string:"c"],
                                        jsi::Value(3),
                                        [self string:"d"],
                                        jsi::Value(4),
                                        jsi::Value(5),
                                        jsi::Value(6),
                                        jsi::Value(7),
                                        jsi::Value(8.5));
                                    XCTAssertEqual(
                                        result.getString(*self->_runtime).utf8(*self->_runtime),
                                        "abcd|1,2,3,4,5,6,7,8.5");
                                  }];
}

- (void)testEveryRegisterAtOnce
{
  // Six objects and eight numbers: the last entry of the call function table.
  [self inBothModesExpectingDirectCall:YES
                                  test:^{
                                    auto result = invokeMethod(
                                        self,
                                        StringKind,
                                        "sixObjects",
                                        @selector(sixObjects:n1:b:n2:c:n3:d:n4:e:n5:f:n6:n7:n8:),
                                        [self string:"a"],
                                        jsi::Value(1),
                                        [self string:"b"],
                                        jsi::Value(2),
                                        [self string:"c"],
                                        jsi::Value(3),
                                        [self string:"d"],
                                        jsi::Value(4),
                                        [self string:"e"],
                                        jsi::Value(5),
                                        [self string:"f"],
                                        jsi::Value(6),
                                        jsi::Value(7),
                                        jsi::Value(8.5));
                                    XCTAssertEqual(
                                        result.getString(*self->_runtime).utf8(*self->_runtime),
                                        "abcdef|1,2,3,4,5,6,7,8.5");
                                  }];
}

- (void)testSixObjectArguments
{
  [self inBothModesExpectingDirectCall:YES
                                  test:^{
                                    auto result = invokeMethod(
                                        self,
                                        StringKind,
                                        "joinA",
                                        @selector(joinA:b:c:d:e:f:),
                                        [self string:"a"],
                                        [self string:"b"],
                                        [self string:"c"],
                                        [self string:"d"],
                                        [self string:"e"],
                                        [self string:"f"]);
                                    XCTAssertEqual(result.getString(*self->_runtime).utf8(*self->_runtime), "abcdef");
                                  }];
}

- (void)testArgumentsBeyondRegistersUseAnInvocation
{
  [self inBothModesExpectingDirectCall:NO
                                  test:^{
                                    auto result = invokeMethod(
                                        self,
                                        StringKind,
                                        "joinA",
                                        @selector(joinA:b:c:d:e:f:g:),
                                        [self string:"a"],
                                        [self string:"b"],
                                        [self string:"c"],
                                        [self string:"d"],
                                        [self string:"e"],
                                        [self string:"f"],
                                        [self string:"g"]);
                                    XCTAssertEqual(result.getString(*self->_runtime).utf8(*self->_runtime), "abcdefg");
                                  }];
  [self inBothModesExpectingDirectCall:NO
                                  test:^{
                                    auto result = invokeMethod(
                                        self,
                                        NumberKind,
                                        "nineNumbers",
                                        @selector(nineNumbers:n2:n3:n4:n5:n6:n7:n8:n9:),
                                        jsi::Value(1),
                                        jsi::Value(2),
                                        jsi::Value(3),
                                        jsi::Value(4),
                                        jsi::Value(5),
                                        jsi::Value(6),
                                        jsi::Value(7),
                                        jsi::Value(8),
                                        jsi::Value(9));
                                    XCTAssertEqual(result.getNumber(), 45);
                                  }];
}

- (void)testFloatArgumentUsesAnInvocation
{
  [self inBothModesExpectingDirectCall:NO
                                  test:^{
                                    // Only the call path is checked: an NSInvocation doesn't convert the number to a
                                    // float.
                                    invokeMethod(self, NumberKind, "halve", @selector(halve:), jsi::Value(3));
                                  }];
}

- (void)testMismatchedArgumentUsesAnInvocation
{
  // A number for a BOOL argument: the call keeps the NSInvocation's behavior.
  [self inBothModesExpectingDirectCall:NO
                                  test:^{
                                    invokeMethod(
                                        self,
                                        NumberKind,
                                        "combineNumber",
                                        @selector(combineNumber:integer:add:),
                                        jsi::Value(1),
                                        jsi::Value(2),
                                        jsi::Value(1));
                                  }];
}

- (void)testRCTConvertArgument
{
  [self inBothModesExpectingDirectCall:YES
                                  test:^{
                                    auto result = invokeMethod(
                                        self,
                                        StringKind,
                                        "absoluteStringOfURL",
                                        @selector(absoluteStringOfURL:),
                                        [self string:"https://reactnative.dev/docs"]);
                                    XCTAssertEqual(
                                        result.getString(*self->_runtime).utf8(*self->_runtime),
                                        "https://reactnative.dev/docs");
                                  }];
}

- (void)testRCTCxxConvertStructArgument
{
  [self inBothModesExpectingDirectCall:YES
                                  test:^{
                                    auto result = invokeMethod(
                                        self,
                                        NumberKind,
                                        "widthOfSize",
                                        @selector(widthOfSize:),
                                        [self eval:"({width: 12.5})"]);
                                    XCTAssertEqual(result.getNumber(), 12.5);
                                  }];
}

- (void)testArrayBufferArgumentIsAliased
{
  [self inBothModesExpectingDirectCall:YES
                                  test:^{
                                    auto buffer = [self eval:"new Uint8Array([1, 2, 3]).buffer"]
                                                      .asObject(*self->_runtime)
                                                      .getArrayBuffer(*self->_runtime);
                                    auto ownsBytes = invokeMethod(
                                        self,
                                        BooleanKind,
                                        "aliasArrayBuffer",
                                        @selector(aliasArrayBuffer:),
                                        jsi::Value(*self->_runtime, buffer));
                                    XCTAssertFalse(ownsBytes.getBool());
                                    XCTAssertEqual(buffer.data(*self->_runtime)[0], 42);
                                  }];
}

- (void)testExceptionBecomesJSError
{
  [self inBothModesExpectingDirectCall:YES
                                  test:^{
                                    try {
                                      invokeMethod(self, ObjectKind, "throwException", @selector(throwException));
                                      XCTFail(@"Expected a JSError");
                                    } catch (const jsi::JSError &error) {
                                      XCTAssertTrue(
                                          error.getMessage().find("Intentional exception") != std::string::npos);
                                    }
                                  }];
}

- (void)testTooManyArgumentsThrows
{
  for (BOOL enabled : {NO, YES}) {
    [self setUpModuleWithDirectSyncCalls:enabled];
    bool threw = false;
    try {
      invokeMethod(self, NumberKind, "echo", @selector(echo:), jsi::Value(1), jsi::Value(2));
    } catch (const jsi::JSError &) {
      threw = true;
    }
    XCTAssertTrue(threw);
  }
}

- (void)testReentrantCall
{
  for (BOOL enabled : {NO, YES}) {
    [self setUpModuleWithDirectSyncCalls:enabled];
    __weak RCTTurboModuleDirectCallTests *weakSelf = self;
    _instance.reenter = ^double(double count) {
      return invokeMethod(weakSelf, NumberKind, "countDown", @selector(countDown:), jsi::Value(count)).getNumber();
    };
    auto result = invokeMethod(self, NumberKind, "countDown", @selector(countDown:), jsi::Value(3));
    XCTAssertEqual(result.getNumber(), 3);
    XCTAssertEqual(_instance.lastCallUsedInvocation, !(enabled && kDirectCallsSupported));
    XCTAssertEqual(_nativeInvoker->syncCallCount, 4);
  }
}

- (void)testCallbackArgument
{
  [self inBothModesExpectingDirectCall:YES
                                  test:^{
                                    auto callback =
                                        [self eval:"(function (value) { globalThis.calledBackWith = value; })"];
                                    auto result = invokeMethod(
                                        self, BooleanKind, "callBack", @selector(callBack:), std::move(callback));
                                    XCTAssertTrue(result.getBool());
                                    self->_jsInvoker->flushQueue();
                                    XCTAssertEqual(
                                        [self eval:"globalThis.calledBackWith"]
                                            .getString(*self->_runtime)
                                            .utf8(*self->_runtime),
                                        "called back");
                                  }];
}

- (void)testNilReturnValueIsNull
{
  [self inBothModesExpectingDirectCall:YES
                                  test:^{
                                    auto result = invokeMethod(self, ObjectKind, "returnNil", @selector(returnNil));
                                    XCTAssertTrue(result.isNull());
                                  }];
}

@end
