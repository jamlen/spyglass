// The window on the Mac: WKWebView in a plain Cocoa window.
#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>

#include <atomic>
#include <utility>

#include "page.h"
#include "spyglass/window/window.h"
#include "words.h"

@interface SpyglassHost
    : NSObject <NSApplicationDelegate, NSWindowDelegate, WKNavigationDelegate, WKScriptMessageHandler>
- (instancetype)initWithEvents:(spyglass::window::Events*)events;
- (void)open;
- (void)shut;
- (void)pass;
@end

@implementation SpyglassHost {
    spyglass::window::Events* _events;
    NSWindow* _window;
    WKWebView* _page;
    NSTimer* _timer;
    // The size of the window's content, before it was made small.
    NSSize _large;
    BOOL _told;
}

- (instancetype)initWithEvents:(spyglass::window::Events*)events {
    if ((self = [super init])) _events = events;
    return self;
}

- (void)open {
    NSMenu* bar = [[NSMenu alloc] init];
    NSMenuItem* appItem = [bar addItemWithTitle:@"" action:nil keyEquivalent:@""];
    appItem.submenu = [[NSMenu alloc] init];
    [appItem.submenu addItemWithTitle:@"Quit Spyglass" action:@selector(terminate:) keyEquivalent:@"q"];
    NSApp.mainMenu = bar;

    const NSRect frame = NSMakeRect(0, 0, 1200, 860);
    _large = frame.size;
    const NSWindowStyleMask style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                                    NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
    _window = [[NSWindow alloc] initWithContentRect:frame
                                          styleMask:style
                                            backing:NSBackingStoreBuffered
                                              defer:NO];
    _window.releasedWhenClosed = NO;
    _window.title = @"Spyglass";
    _window.delegate = self;
    [_window center];

    WKWebViewConfiguration* setup = [[WKWebViewConfiguration alloc] init];
    setup.websiteDataStore = [WKWebsiteDataStore nonPersistentDataStore];
    [setup.userContentController addScriptMessageHandler:self name:@"spyglass"];
    _page = [[WKWebView alloc] initWithFrame:frame configuration:setup];
    _page.navigationDelegate = self;
    _window.contentView = _page;
    [self show];
    [_window makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];

    __weak SpyglassHost* host = self;
    _timer = [NSTimer scheduledTimerWithTimeInterval:1
                                             repeats:YES
                                               block:^(NSTimer*) {
                                                 [host second];
                                               }];
}

- (void)show {
    [_page loadHTMLString:@(spyglass::window::kPage) baseURL:nil];
}

- (void)shut {
    [_timer invalidate];
    // The controller holds its handler, which holds the page.
    [_page.configuration.userContentController removeScriptMessageHandlerForName:@"spyglass"];
    _window.delegate = nil;
    [_window close];
}

- (void)second {
    // macOS keeps the web view's processes to itself, so their memory isn't known.
    _events->everySecond({.shown = [self shown] == YES, .pageBytes = std::nullopt});
}

- (BOOL)shown {
    return _window.visible && !_window.miniaturized;
}

- (void)pass {
    for (const std::string& message : _events->take([self shown] == YES)) {
        NSString* call = [NSString stringWithFormat:@"spyglassNews(%@)", @(message.c_str())];
        [_page evaluateJavaScript:call completionHandler:nil];
    }
}

- (void)windowDidMiniaturize:(NSNotification*)__unused note {
    [self pass];
}

- (void)windowDidDeminiaturize:(NSNotification*)__unused note {
    [self pass];
}

- (void)userClosed {
    if (_told) return;
    _told = YES;
    // The app gives the camera back first, then calls `close`.
    [_window orderOut:nil];
    [self pass];
    _events->closed();
}

- (BOOL)windowShouldClose:(NSWindow*)__unused sender {
    [self userClosed];
    return NO;
}

- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication*)__unused sender {
    [self userClosed];
    return NSTerminateCancel;
}

- (void)userContentController:(WKUserContentController*)__unused controller
      didReceiveScriptMessage:(WKScriptMessage*)message {
    if (![message.body isKindOfClass:[NSString class]]) return;
    const std::string said = ((NSString*)message.body).UTF8String;
    if (said == spyglass::window::kSmall || said == spyglass::window::kLarge) {
        [self resize:said == spyglass::window::kSmall];
        return;
    }
    if (said.starts_with(spyglass::window::kColours)) {
        [self colourFrame:said.substr(spyglass::window::kColours.size())];
        return;
    }
    _events->received(said);
    [self pass];
}

// The page sees the window's own colours as the system's, so those are only set to what the user chose.
- (void)colourFrame:(const std::string&)colours {
    NSAppearanceName name = nil;
    if (colours.starts_with("light")) name = NSAppearanceNameAqua;
    if (colours.starts_with("dark")) name = NSAppearanceNameDarkAqua;
    _window.appearance = name ? [NSAppearance appearanceNamed:name] : nil;
}

// The window keeps its top left corner.
- (void)resize:(BOOL)small {
    // A full-screen window has no size to change.
    if (_window.styleMask & NSWindowStyleMaskFullScreen) return;
    if (small) _large = _window.contentView.frame.size;
    const NSRect was = _window.frame;
    const NSSize inside = small ? NSMakeSize(620, 140) : _large;
    NSRect frame = [_window frameRectForContentRect:NSMakeRect(0, 0, inside.width, inside.height)];
    frame.origin = NSMakePoint(NSMinX(was), NSMaxY(was) - NSHeight(frame));
    [_window setFrame:frame display:YES];
}

// The page is ours, and nothing else is to be shown in its place.
- (void)webView:(WKWebView*)__unused view
    decidePolicyForNavigationAction:(WKNavigationAction*)action
                    decisionHandler:(void (^)(WKNavigationActionPolicy))decide {
    const BOOL ours = [action.request.URL.absoluteString isEqualToString:@"about:blank"];
    decide(ours ? WKNavigationActionPolicyAllow : WKNavigationActionPolicyCancel);
}

- (void)webViewWebContentProcessDidTerminate:(WKWebView*)__unused view {
    [self show];
}

@end

namespace spyglass::window {

struct Window::Impl {
    Events events;
    // The page is to be passed its messages, so it needn't be asked again.
    std::atomic<bool> poked{false};
    SpyglassHost* host = nil;
    // Whether `run` is to end, and whether it can be told to: only touched on the main thread.
    bool closing = false;
    bool running = false;
};

Window::Window(std::filesystem::path, Events events) : impl_(std::make_unique<Impl>()) {
    impl_->events = std::move(events);
}

Window::~Window() = default;

std::optional<Failure> Window::run() {
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        SpyglassHost* host = [[SpyglassHost alloc] initWithEvents:&impl_->events];
        NSApp.delegate = host;
        impl_->host = host;
        // Or macOS slows the camera's loop down while the window is hidden.
        id<NSObject> awake = [NSProcessInfo.processInfo
            beginActivityWithOptions:NSActivityUserInitiatedAllowingIdleSystemSleep |
                                     NSActivityLatencyCritical
                              reason:@"answering the sim's frames"];
        [host open];
        impl_->running = true;
        [NSApp run];
        impl_->running = false;
        impl_->host = nil;
        [host shut];
        NSApp.delegate = nil;
        [NSProcessInfo.processInfo endActivity:awake];
    }
    return std::nullopt;
}

void Window::poke() {
    Impl* const impl = impl_.get();
    if (impl->poked.exchange(true)) return;
    dispatch_async(dispatch_get_main_queue(), ^{
      impl->poked = false;
      [impl->host pass];
    });
}

void Window::close() {
    Impl* const impl = impl_.get();
    // It waits its turn there until `run` runs the main thread's queue.
    dispatch_async(dispatch_get_main_queue(), ^{
      if (!impl->running || impl->closing) return;
      impl->closing = true;
      [NSApp stop:nil];
      // `stop` takes hold after the next event.
      [NSApp postEvent:[NSEvent otherEventWithType:NSEventTypeApplicationDefined
                                          location:NSZeroPoint
                                     modifierFlags:0
                                         timestamp:0
                                      windowNumber:0
                                           context:nil
                                           subtype:0
                                             data1:0
                                             data2:0]
               atStart:YES];
    });
}

}  // namespace spyglass::window
