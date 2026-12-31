#import <Foundation/Foundation.h>
#include <dispatch/dispatch.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <mach/mach_time.h>
@interface LSApplicationProxy : NSObject
+ (instancetype)applicationProxyForIdentifier:(NSString *)identifier;
- (NSURL *)bundleURL;
- (BOOL)isInstalled;
@end
static BOOL resolves(Class cls, NSString *bid, NSString *path) {
    LSApplicationProxy *p=[cls applicationProxyForIdentifier:bid];
    return [p respondsToSelector:@selector(isInstalled)] &&
           [p respondsToSelector:@selector(bundleURL)] && [p isInstalled] &&
           [[[p bundleURL] path] isEqualToString:path];
}
static void query(void *unused) {
    (void)unused;
    for(int i=0;i<90;i++) {
        @autoreleasepool {
            @try {
                Class cls=NSClassFromString(@"LSApplicationProxy");
                if ([cls respondsToSelector:@selector(applicationProxyForIdentifier:)] &&
                    resolves(cls,@"com.apple.Preferences",@"/Applications/Preferences.app") &&
                    resolves(cls,@"com.apple.calculator",@"/Applications/Calculator.app")) {
                    int fd=open("/private/var/tmp/gta4l-ls-ready",O_CREAT|O_EXCL|O_NOFOLLOW|O_WRONLY,0600);
                    if(fd>=0){
                        ssize_t n=write(fd,"LS24B119",8);
                        close(fd);
                        if(n==8)return;
                    }
                }
            } @catch(id error) { (void)error; }
        }
        sleep(30);
    }
}
__attribute__((constructor)) static void observe(void) {
    if(strcmp(getprogname(),"SpringBoard"))return;
    dispatch_after_f(dispatch_time(DISPATCH_TIME_NOW,120LL*NSEC_PER_SEC),
        dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_LOW,0),NULL,query);
}
