/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <FBReactNativeSpec/FBReactNativeSpec.h>
#import <OCMock/OCMock.h>
#import <React/RCTBackedTextInputDelegate.h>
#import <React/RCTBlobManager.h>
#import <React/RCTBridgeModuleDecorator.h>
#import <React/RCTFileReaderModule.h>
#import <React/RCTTextInputComponentView.h>
#import <React/RCTTurboModuleRegistry.h>
#import <XCTest/XCTest.h>
#import <hermes/hermes.h>
#import <jsi/JSIDynamic.h>
#import <react/renderer/components/iostextinput/TextInputShadowNode.h>
#import <react/renderer/core/EventDispatcher.h>
#import <react/renderer/core/RawPropsParser.h>
#import <react/renderer/runtimescheduler/RuntimeScheduler.h>
#import <react/utils/FollyConvert.h>
#import <react/utils/ManagedObjectWrapper.h>

using namespace facebook::react;

static NSString *const kPNGType = @"public.png";

// Gives `RCTTextInputComponentView` and `RCTFileReaderModule` a real Blob module.
@interface RCTTestPasteModuleRegistry : NSObject <RCTTurboModuleRegistry>
@property (nonatomic, strong) RCTBlobManager *blobManager;
@end

@implementation RCTTestPasteModuleRegistry

- (id)moduleForName:(const char *)moduleName
{
  return strcmp(moduleName, "BlobModule") == 0 ? _blobManager : nil;
}

- (id)moduleForName:(const char *)moduleName warnOnLookupFailure:(__unused BOOL)warnOnLookupFailure
{
  return [self moduleForName:moduleName];
}

- (BOOL)moduleIsInitialized:(const char *)moduleName
{
  return [self moduleForName:moduleName] != nil;
}

@end

namespace {

// Records the payloads of the `paste` events, as JavaScript receives them.
class PasteEventRecorder {
 public:
  PasteEventRecorder() : runtimeScheduler_([](std::function<void(facebook::jsi::Runtime &)> && /*callback*/) {})
  {
    StatePipe statePipe = [](const StateUpdate & /*update*/) {};
    auto ownerBox = std::make_shared<EventBeat::OwnerBox>();
    dispatcher_ = std::make_shared<EventDispatcher>(
        EventQueueProcessor({}, {}, statePipe, {}),
        std::make_unique<EventBeat>(ownerBox, runtimeScheduler_),
        statePipe,
        std::weak_ptr<EventLogger>{});
    ownerBox->owner = dispatcher_;
    // Return true to keep the event out of the queue, which needs a React instance to drain.
    dispatcher_->addListener(std::make_shared<const EventListener>([this](const RawEvent &event) {
      if (event.type == "topPaste") {
        auto payload = event.eventPayload->asJSIValue(*runtime_);
        [events addObject:convertFollyDynamicToId(facebook::jsi::dynamicFromValue(*runtime_, payload))];
      }
      return true;
    }));
    eventEmitter = std::make_shared<TextInputEventEmitter>(nullptr, dispatcher_);
  }

  NSMutableArray<NSDictionary *> *events = [NSMutableArray new];
  std::shared_ptr<TextInputEventEmitter> eventEmitter;

 private:
  std::unique_ptr<facebook::jsi::Runtime> runtime_ = facebook::hermes::makeHermesRuntime();
  RuntimeScheduler runtimeScheduler_;
  std::shared_ptr<EventDispatcher> dispatcher_;
};

} // namespace

/** Tests the files that `onPaste` receives, from the pasteboard to `FileReader`. */
@interface RCTTextInputPasteTests : XCTestCase
@end

@implementation RCTTextInputPasteTests {
  RCTTestPasteModuleRegistry *_turboModuleRegistry;
  RCTFileReaderModule *_fileReader;
  RCTTextInputComponentView<RCTBackedTextInputDelegate> *_view;
  std::unique_ptr<PasteEventRecorder> _recorder;
  std::shared_ptr<const TextInputProps> _props;
  State::Shared _state;
  UIPasteboard *_pasteboard;
  id _pasteboardClassMock;
  NSData *_content;
}

- (void)setUp
{
  [super setUp];
  _content = [@"file content" dataUsingEncoding:NSUTF8StringEncoding];

  // Do not change the clipboard of the simulator, which can be shared with the Mac.
  _pasteboard = [UIPasteboard pasteboardWithUniqueName];
  _pasteboardClassMock = OCMClassMock([UIPasteboard class]);
  OCMStub(ClassMethod([_pasteboardClassMock generalPasteboard])).andReturn(_pasteboard);

  _turboModuleRegistry = [RCTTestPasteModuleRegistry new];
  _turboModuleRegistry.blobManager = [RCTBlobManager new];
  [_turboModuleRegistry.blobManager initialize];
  [_turboModuleRegistry.blobManager setValue:dispatch_queue_create("RCTTextInputPasteTests", DISPATCH_QUEUE_SERIAL)
                                      forKey:@"methodQueue"];
  RCTModuleRegistry *moduleRegistry = [RCTModuleRegistry new];
  [moduleRegistry setTurboModuleRegistry:_turboModuleRegistry];
  _fileReader = [RCTFileReaderModule new];
  [_fileReader setValue:moduleRegistry forKey:@"moduleRegistry"];

  _recorder = std::make_unique<PasteEventRecorder>();
  _view = (RCTTextInputComponentView<RCTBackedTextInputDelegate> *)[RCTTextInputComponentView new];
  [self setAcceptPasteTypes:@[ @"image/*" ]];
  auto stateData = std::make_shared<TextInputState>();
  stateData->bridgeModuleDecorator =
      wrapManagedObject([[RCTBridgeModuleDecorator alloc] initWithViewRegistry:nil
                                                                moduleRegistry:moduleRegistry
                                                                 bundleManager:nil
                                                             callableJSModules:nil
                                                                 launchOptions:nil
                                                             performanceLogger:nil]);
  _state = std::make_shared<const TextInputShadowNode::ConcreteState>(stateData, ShadowNodeFamily::Weak{});
  [_view updateState:_state oldState:nullptr];
  [_view updateEventEmitter:_recorder->eventEmitter];
}

- (void)tearDown
{
  [_pasteboardClassMock stopMocking];
  [UIPasteboard removePasteboardWithName:_pasteboard.name];
  _view = nil;
  _recorder.reset();
  [super tearDown];
}

- (void)testFileArrivesWithItsData
{
  XCTAssertFalse([self pasteProviders:@[ [self providerWithData:_content] ]]);

  NSArray<NSDictionary *> *files = [self filesOfEvent:0];
  XCTAssertEqual(files.count, 1u);
  XCTAssertEqualObjects(files[0][@"type"], @"image/png");
  XCTAssertEqualObjects(files[0][@"name"], @"image.png");
  XCTAssertEqualObjects(files[0][@"size"], @(_content.length));
  [self assertFile:files[0] canBeReadAs:_content];
}

- (void)testEmptyFileCanBeRead
{
  [self pasteProviders:@[ [self providerWithData:[NSData data]] ]];

  NSArray<NSDictionary *> *files = [self filesOfEvent:0];
  XCTAssertEqual(files.count, 1u);
  [self assertFile:files[0] canBeReadAs:[NSData data]];
}

- (void)testFileThatFailsToLoadArrivesButCannotBeRead
{
  // The default paste does not run, because the event has the file.
  XCTAssertFalse([self pasteProviders:@[ [self providerWithData:nil] ]]);

  NSArray<NSDictionary *> *files = [self filesOfEvent:0];
  XCTAssertEqual(files.count, 1u);
  XCTAssertEqualObjects(files[0][@"type"], @"image/png");
  XCTAssertEqualObjects(files[0][@"name"], @"image.png");
  XCTAssertEqualObjects(files[0][@"size"], @0);
  [self assertFileCannotBeRead:files[0]];
}

- (void)testUnreadableFileDoesNotAffectOtherFilesOfThePaste
{
  NSData *otherContent = [@"other" dataUsingEncoding:NSUTF8StringEncoding];
  // UIKit stops saving a clipboard at the first item that fails, so the pasteboard cannot hold this mix. The files of
  // other apps can still fail one by one, for example when the clipboard changes during the load.
  _pasteboard.itemProviders =
      @[ [self providerWithData:_content], [self providerWithData:_content], [self providerWithData:_content] ];
  id pasteboardMock = OCMPartialMock(_pasteboard);
  OCMStub([pasteboardMock itemProviders]).andReturn((@[
    [self providerWithData:_content],
    [self providerWithData:nil],
    [self providerWithData:otherContent],
  ]));
  [_view textInputShouldPaste];
  [pasteboardMock stopMocking];

  NSArray<NSDictionary *> *files = [self filesOfEvent:0];
  XCTAssertEqual(files.count, 3u);
  [self assertFile:files[0] canBeReadAs:_content];
  [self assertFileCannotBeRead:files[1]];
  [self assertFile:files[2] canBeReadAs:otherContent];
}

- (void)testNoEventWhenOnPasteIsRemovedDuringTheLoad
{
  [self pasteProviders:@[ [self providerWithData:_content] ]];
  [self setAcceptPasteTypes:nil];
  XCTestExpectation *loaded = [self expectationForPredicate:[NSPredicate predicateWithBlock:^BOOL(id view, id _) {
                                      return [[view valueForKey:@"_pendingPasteLoads"] isEqual:@0];
                                    }]
                                        evaluatedWithObject:_view
                                                    handler:nil];
  [self waitForExpectations:@[ loaded ] timeout:10];

  XCTAssertEqual(_recorder->events.count, 0u);
}

- (void)testLoadThatDoesNotFinishDoesNotBlockTheNextInputOfTheView
{
  NSItemProvider *endlessProvider = [NSItemProvider new];
  [endlessProvider registerDataRepresentationForTypeIdentifier:kPNGType
                                                    visibility:NSItemProviderRepresentationVisibilityAll
                                                   loadHandler:^NSProgress *(__unused id completion) {
                                                     return nil;
                                                   }];
  // UIKit loads the data to save a clipboard, so the pasteboard cannot hold this provider.
  _pasteboard.itemProviders = @[ [self providerWithData:_content] ];
  id pasteboardMock = OCMPartialMock(_pasteboard);
  OCMStub([pasteboardMock itemProviders]).andReturn(@[ endlessProvider ]);
  [_view textInputShouldPaste];
  [pasteboardMock stopMocking];

  [_view prepareForRecycle];
  _recorder = std::make_unique<PasteEventRecorder>();
  [self setAcceptPasteTypes:@[ @"image/*" ]];
  [_view updateState:_state oldState:nullptr];
  [_view updateEventEmitter:_recorder->eventEmitter];

  [self pasteProviders:@[ [self providerWithData:_content] ]];
  NSArray<NSDictionary *> *files = [self filesOfEvent:0];
  XCTAssertEqual(files.count, 1u);
}

#pragma mark - Helpers

- (void)setAcceptPasteTypes:(nullable NSArray<NSString *> *)types
{
  ContextContainer contextContainer;
  PropsParserContext parserContext{-1, contextContainer};
  RawPropsParser parser;
  parser.prepare<TextInputProps>();
  RawProps rawProps(convertIdToFollyDynamic(@{@"acceptPasteTypes" : types ?: [NSNull null]}));
  rawProps.parse(parser);
  auto oldProps = _props;
  _props = std::make_shared<TextInputProps>(parserContext, oldProps ? *oldProps : TextInputProps{}, rawProps);
  [_view updateProps:_props oldProps:oldProps];
}

// Without data, the app that owns the file fails to give it.
- (NSItemProvider *)providerWithData:(nullable NSData *)data
{
  NSItemProvider *provider = [NSItemProvider new];
  [provider registerDataRepresentationForTypeIdentifier:kPNGType
                                             visibility:NSItemProviderRepresentationVisibilityAll
                                            loadHandler:^NSProgress *(void (^completion)(NSData *, NSError *)) {
                                              completion(
                                                  data,
                                                  data != nil ? nil
                                                              : [NSError errorWithDomain:NSCocoaErrorDomain
                                                                                    code:NSFileReadUnknownError
                                                                                userInfo:nil]);
                                              return nil;
                                            }];
  return provider;
}

// Returns whether the default paste runs.
- (BOOL)pasteProviders:(NSArray<NSItemProvider *> *)providers
{
  _pasteboard.itemProviders = providers;
  return [_view textInputShouldPaste];
}

- (NSArray<NSDictionary *> *)filesOfEvent:(NSUInteger)index
{
  NSArray *events = _recorder->events;
  XCTestExpectation *received = [self expectationForPredicate:[NSPredicate predicateWithFormat:@"@count > %d", index]
                                          evaluatedWithObject:events
                                                      handler:nil];
  [self waitForExpectations:@[ received ] timeout:10];
  return events[index][@"clipboardData"][@"files"];
}

// The same call as `FileReader.readAsDataURL(file)`. One of the blocks runs before this method returns.
- (void)readFile:(NSDictionary *)file
         resolve:(void (^)(NSString *dataURL))resolve
          reject:(void (^)(NSString *message))reject
{
  [(id<NativeFileReaderModuleSpec>)_fileReader readAsDataURL:file
      resolve:^(id result) {
        resolve(result);
      }
      reject:^(__unused NSString *code, NSString *message, __unused NSError *error) {
        reject(message);
      }];
  dispatch_sync(
      _turboModuleRegistry.blobManager.methodQueue,
      ^{
      });
}

- (void)assertFile:(NSDictionary *)file canBeReadAs:(NSData *)content
{
  __block NSString *dataURL;
  [self readFile:file
      resolve:^(NSString *result) {
        dataURL = result;
      }
      reject:^(NSString *message) {
        XCTFail(@"%@", message);
      }];
  NSString *expected = [@"data:image/png;base64," stringByAppendingString:[content base64EncodedStringWithOptions:0]];
  XCTAssertEqualObjects(dataURL, expected);
}

// `FileReader` gives a `NotReadableError` when the native module rejects.
- (void)assertFileCannotBeRead:(NSDictionary *)file
{
  __block NSString *error;
  [self readFile:file
      resolve:^(NSString *result) {
        XCTFail(@"The file was read: %@", result);
      }
      reject:^(NSString *message) {
        error = message;
      }];
  XCTAssertNotNil(error);
}

@end
