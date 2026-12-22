#include "CoreMinimal.h"
#if PLATFORM_IOS
#import <UIKit/UIKit.h>
#import <dispatch/dispatch.h>

void DashDeckImpact()
{
    dispatch_async(dispatch_get_main_queue(), ^{
        @autoreleasepool {
            if (@available(iOS 10.0, *)) {
                UIImpactFeedbackGenerator* feedback =
                    [[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleLight];
                [feedback impactOccurred];
#if !__has_feature(objc_arc)
                [feedback release];
#endif
            }
        }
    });
}
#endif
