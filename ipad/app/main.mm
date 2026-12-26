// SPDX-License-Identifier: GPL-3.0-only
#import <UIKit/UIKit.h>
#include "Bridge.h"

@interface Delegate : UIResponder <UIApplicationDelegate>
@property(nonatomic, strong) UIWindow *window;
@end

@implementation Delegate
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options {
    self.window = [[UIWindow alloc] initWithFrame:UIScreen.mainScreen.bounds];
    UIViewController *root = [UIViewController new];
    root.view.backgroundColor = UIColor.systemBackgroundColor;
    UILabel *label = [[UILabel alloc] initWithFrame:root.view.bounds];
    label.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    label.textAlignment = NSTextAlignmentCenter;
    label.text = quill::engineCheck() ? @"Quillstand · Engine ready" : @"Engine check failed";
    [root.view addSubview:label];
    self.window.rootViewController = root;
    [self.window makeKeyAndVisible];
    if ([NSProcessInfo.processInfo.arguments containsObject:@"-Smoke"] && quill::engineCheck()
        && [UIFont fontWithName:@"Bravura" size:40]) {
        [@"ready" writeToFile:[NSHomeDirectory() stringByAppendingPathComponent:[@"tmp" stringByAppendingPathComponent:NSProcessInfo.processInfo.arguments.lastObject.lastPathComponent]]
                    atomically:YES encoding:NSUTF8StringEncoding error:nil];
    }
    return YES;
}
@end
int main(int argc, char **argv) {
    @autoreleasepool { return UIApplicationMain(argc, argv, nil, NSStringFromClass(Delegate.class)); }
}
