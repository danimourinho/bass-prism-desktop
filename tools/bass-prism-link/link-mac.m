// Bass Prism Link for macOS.
// When the player picks a cabinet IR on tone3000.com, the browser opens a bassprismfree://callback?... address.
// macOS starts this little app (no window, no Dock icon) with that address; it drops the address in a file in
// the TONE3000 folder, where the Bass Prism pedal face (inside the music program) picks it up, and quits.
#import <Cocoa/Cocoa.h>

static void dropAddress(NSString* url)
{
    if (![[url lowercaseString] hasPrefix:@"bassprismfree:"] || url.length > 8000) return;
    NSURLComponents* parts = [NSURLComponents componentsWithString:url];
    NSString* state = nil;
    for (NSURLQueryItem* item in parts.queryItems)
        if ([item.name isEqualToString:@"state"]) state = item.value;
    if (state.length == 0 || state.length > 128) return;
    NSCharacterSet* ok = [NSCharacterSet characterSetWithCharactersInString:
        @"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_"];
    if ([state rangeOfCharacterFromSet:[ok invertedSet]].location != NSNotFound) return;   // it names the file
    NSString* dir = [NSHomeDirectory() stringByAppendingPathComponent:
        @"Library/Application Support/HLG Audio Labs/Bass Prism/TONE3000/inbox"];
    [[NSFileManager defaultManager] createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil];
    NSString* file = [dir stringByAppendingPathComponent:[state stringByAppendingString:@".url"]];
    [url writeToFile:file atomically:YES encoding:NSUTF8StringEncoding error:nil];
}

@interface LinkDelegate : NSObject <NSApplicationDelegate>
@end

@implementation LinkDelegate
- (void)applicationWillFinishLaunching:(NSNotification*)note
{
    [[NSAppleEventManager sharedAppleEventManager] setEventHandler:self
                                                       andSelector:@selector(getUrl:withReply:)
                                                     forEventClass:kInternetEventClass
                                                        andEventID:kAEGetURL];
}
- (void)getUrl:(NSAppleEventDescriptor*)event withReply:(NSAppleEventDescriptor*)reply
{
    dropAddress([[event paramDescriptorForKeyword:keyDirectObject] stringValue]);
    [NSApp terminate:nil];
}
- (void)applicationDidFinishLaunching:(NSNotification*)note
{
    // opened by hand, with no address: nothing to do
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(5 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
        [NSApp terminate:nil];
    });
}
@end

int main(int argc, const char* argv[])
{
    (void)argc; (void)argv;
    @autoreleasepool {
        NSApplication* app = [NSApplication sharedApplication];
        LinkDelegate* d = [LinkDelegate new];
        app.delegate = d;
        [app run];
    }
    return 0;
}
