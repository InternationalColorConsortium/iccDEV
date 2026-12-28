/*
 * Copyright (c) International Color Consortium.
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 *     1. Redistributions of source code must retain the above copyright notice,
 *        this list of conditions and the following disclaimer.
 *
 *     2. Redistributions in binary form must reproduce the above copyright
 *        notice, this list of conditions and the following disclaimer in the
 *        documentation and/or other materials provided with the distribution.
 *
 *     3. Neither the name of International Color Consortium (ICC) nor the names of
 *        its contributors may be used to endorse or promote products derived from
 *        this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR
 * ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */
#import <UIKit/UIKit.h>
#import "ApplyPreviewHost.h"
#import "../ios-common/PhotoSaveView.h"

@interface IccApplyPreviewAppDelegate : UIResponder <UIApplicationDelegate>
@end

@interface IccApplyPreviewSceneDelegate : UIResponder <UIWindowSceneDelegate>
@property(nonatomic, strong) UIWindow *window;
@end

static UIColor *IccDevBrandBlue(void)
{
  if (@available(iOS 13.0, *)) {
    return [UIColor colorWithDynamicProvider:^UIColor *(UITraitCollection *traits) {
      if (traits.userInterfaceStyle == UIUserInterfaceStyleDark) {
        return [UIColor colorWithRed:91.0 / 255.0
                               green:173.0 / 255.0
                                blue:217.0 / 255.0
                               alpha:1.0];
      }
      return [UIColor colorWithRed:3.0 / 255.0
                             green:102.0 / 255.0
                              blue:153.0 / 255.0
                             alpha:1.0];
    }];
  }
  return [UIColor colorWithRed:3.0 / 255.0
                         green:102.0 / 255.0
                          blue:153.0 / 255.0
                         alpha:1.0];
}

@implementation IccApplyPreviewSceneDelegate
- (void)scene:(UIScene *)scene
willConnectToSession:(UISceneSession *)session
      options:(UISceneConnectionOptions *)connectionOptions
{
  (void)session;
  (void)connectionOptions;
  if (![scene isKindOfClass:[UIWindowScene class]])
    return;
  UIWindowScene *windowScene = (UIWindowScene *)scene;
  self.window = [[UIWindow alloc] initWithWindowScene:windowScene];
  UIViewController *controller = [[UIViewController alloc] init];
  controller.view.backgroundColor = [UIColor systemBackgroundColor];
  const BOOL isPad =
    [UIDevice currentDevice].userInterfaceIdiom == UIUserInterfaceIdiomPad;

  UIImageView *logo = [[UIImageView alloc] initWithImage:[UIImage imageNamed:@"ICCLogo"]];
  logo.contentMode = UIViewContentModeScaleAspectFit;
  logo.translatesAutoresizingMaskIntoConstraints = NO;

  UILabel *title = [[UILabel alloc] init];
  title.text = @"International Color Consortium";
  title.font = [UIFont preferredFontForTextStyle:UIFontTextStyleTitle1];
  title.textAlignment = NSTextAlignmentCenter;
  title.adjustsFontForContentSizeCategory = YES;
  title.translatesAutoresizingMaskIntoConstraints = NO;

  UILabel *subtitle = [[UILabel alloc] init];
  subtitle.text = @"Making color seamless between devices and documents";
  subtitle.font = [UIFont preferredFontForTextStyle:UIFontTextStyleSubheadline];
  subtitle.textAlignment = NSTextAlignmentCenter;
  subtitle.textColor = [UIColor secondaryLabelColor];
  subtitle.numberOfLines = 0;
  subtitle.adjustsFontForContentSizeCategory = YES;
  subtitle.translatesAutoresizingMaskIntoConstraints = NO;

  UIButton *iccLink = [UIButton buttonWithType:UIButtonTypeSystem];
  [iccLink setTitle:@"International Color Consortium - color.org"
           forState:UIControlStateNormal];
  iccLink.titleLabel.font =
    [UIFont preferredFontForTextStyle:UIFontTextStyleSubheadline];
  iccLink.translatesAutoresizingMaskIntoConstraints = NO;
  [iccLink addAction:[UIAction actionWithHandler:^(__kindof UIAction *action) {
    (void)action;
    NSURL *url = [NSURL URLWithString:@"https://www.color.org/"];
    [[UIApplication sharedApplication] openURL:url options:@{}
                             completionHandler:nil];
  }] forControlEvents:UIControlEventTouchUpInside];

  UIButton *repoLink = [UIButton buttonWithType:UIButtonTypeSystem];
  [repoLink setTitle:@"iccDEV Repository" forState:UIControlStateNormal];
  repoLink.titleLabel.font =
    [UIFont preferredFontForTextStyle:UIFontTextStyleSubheadline];
  repoLink.translatesAutoresizingMaskIntoConstraints = NO;
  [repoLink addAction:[UIAction actionWithHandler:^(__kindof UIAction *action) {
    (void)action;
    NSURL *url =
      [NSURL URLWithString:@"https://github.com/InternationalColorConsortium/iccDEV"];
    [[UIApplication sharedApplication] openURL:url options:@{}
                             completionHandler:nil];
  }] forControlEvents:UIControlEventTouchUpInside];

  UISegmentedControl *size =
    [[UISegmentedControl alloc] initWithItems:@[@"128", @"256", @"384"]];
  size.selectedSegmentIndex = 1;
  size.translatesAutoresizingMaskIntoConstraints = NO;

  UISegmentedControl *interpolation =
    [[UISegmentedControl alloc] initWithItems:@[@"Linear", @"Tetra"]];
  interpolation.selectedSegmentIndex = 0;
  interpolation.translatesAutoresizingMaskIntoConstraints = NO;

  UISegmentedControl *intent = [[UISegmentedControl alloc]
    initWithItems:@[@"Perceptual", @"Relative", @"Saturation", @"Absolute"]];
  intent.selectedSegmentIndex = icRelativeColorimetric;
  NSArray<NSString *> *args = [NSProcessInfo processInfo].arguments;
  NSUInteger option = [args indexOfObject:@"--intent"];
  if (option != NSNotFound) {
    NSArray *names = @[@"perceptual", @"relative", @"saturation", @"absolute"];
    NSUInteger index = option + 1 < args.count ? [names indexOfObject:args[option + 1]] : NSNotFound;
    intent.selectedSegmentIndex = index == NSNotFound ? UISegmentedControlNoSegment
                                                     : static_cast<NSInteger>(index);
  }
  intent.apportionsSegmentWidthsByContent = YES;
  intent.accessibilityLabel = @"Rendering intent";
  intent.translatesAutoresizingMaskIntoConstraints = NO;

  UILabel *intentNote = [[UILabel alloc] init];
  intentNote.numberOfLines = 0;
  intentNote.font = [UIFont preferredFontForTextStyle:UIFontTextStyleFootnote];
  intentNote.textColor = [UIColor secondaryLabelColor];
  intentNote.adjustsFontForContentSizeCategory = YES;
  intentNote.translatesAutoresizingMaskIntoConstraints = NO;

  UIButton *run = [UIButton buttonWithType:UIButtonTypeSystem];
  UIButtonConfiguration *runConfig = [UIButtonConfiguration filledButtonConfiguration];
  runConfig.title = @"Run Apply Preview";
  runConfig.baseBackgroundColor = IccDevBrandBlue();
  runConfig.baseForegroundColor = [UIColor whiteColor];
  runConfig.contentInsets = NSDirectionalEdgeInsetsMake(10, 16, 10, 16);
  run.configuration = runConfig;
  run.titleLabel.font =
    [UIFont preferredFontForTextStyle:UIFontTextStyleHeadline];
  run.translatesAutoresizingMaskIntoConstraints = NO;

  UIButton *share = [UIButton buttonWithType:UIButtonTypeSystem];
  UIButtonConfiguration *shareConfig =
    [UIButtonConfiguration borderedButtonConfiguration];
  shareConfig.title = @"Share Report";
  shareConfig.baseForegroundColor = IccDevBrandBlue();
  shareConfig.contentInsets = NSDirectionalEdgeInsetsMake(10, 16, 10, 16);
  share.configuration = shareConfig;
  share.titleLabel.font =
    [UIFont preferredFontForTextStyle:UIFontTextStyleHeadline];
  share.translatesAutoresizingMaskIntoConstraints = NO;

  IccPhotoSaveView *save = [[IccPhotoSaveView alloc] initWithPanelName:@"applied"];

  UIImageView *source = [[UIImageView alloc] init];
  UIImageView *applied = [[UIImageView alloc] init];
  UIImageView *delta = [[UIImageView alloc] init];
  NSArray<UIImageView *> *images = @[source, applied, delta];
  for (UIImageView *image in images) {
    image.contentMode = UIViewContentModeScaleAspectFit;
    image.backgroundColor = [UIColor secondarySystemBackgroundColor];
    image.layer.borderColor = [UIColor separatorColor].CGColor;
    image.layer.borderWidth = 1.0;
    image.translatesAutoresizingMaskIntoConstraints = NO;
  }

  UILabel *(^label)(NSString *) = ^UILabel *(NSString *text) {
    UILabel *view = [[UILabel alloc] init];
    view.text = text;
    view.font = [UIFont preferredFontForTextStyle:UIFontTextStyleHeadline];
    view.numberOfLines = 0;
    view.adjustsFontForContentSizeCategory = YES;
    view.translatesAutoresizingMaskIntoConstraints = NO;
    return view;
  };

  UILabel *deltaNote = [[UILabel alloc] init];
  deltaNote.text =
    @"The panels show RGB values in sRGB. The delta shows absolute channel "
     "differences amplified 12x.";
  deltaNote.font = [UIFont preferredFontForTextStyle:UIFontTextStyleFootnote];
  deltaNote.textColor = [UIColor secondaryLabelColor];
  deltaNote.numberOfLines = 0;
  deltaNote.adjustsFontForContentSizeCategory = YES;
  deltaNote.translatesAutoresizingMaskIntoConstraints = NO;

  UITextView *report = [[UITextView alloc] initWithFrame:CGRectZero];
  report.editable = NO;
  report.selectable = YES;
  report.scrollEnabled = isPad ? YES : NO;
  report.showsVerticalScrollIndicator = isPad ? YES : NO;
  report.backgroundColor = [UIColor secondarySystemBackgroundColor];
  report.textColor = [UIColor labelColor];
  report.textContainerInset = UIEdgeInsetsMake(isPad ? 8 : 12,
                                               isPad ? 10 : 12,
                                               isPad ? 8 : 12,
                                               isPad ? 10 : 12);
  report.font = [UIFont monospacedSystemFontOfSize:isPad ? 13 : 14
                                            weight:UIFontWeightRegular];
  report.text = @"Apply preview ready.";
  report.translatesAutoresizingMaskIntoConstraints = NO;
  [report setContentHuggingPriority:UILayoutPriorityDefaultLow
                             forAxis:UILayoutConstraintAxisVertical];

  UIStackView *(^controlPanel)(NSString *, UIControl *) =
    ^UIStackView *(NSString *text, UIControl *control) {
      UIStackView *panel = [[UIStackView alloc]
        initWithArrangedSubviews:@[label(text), control]];
      panel.axis = UILayoutConstraintAxisVertical;
      panel.alignment = UIStackViewAlignmentFill;
      panel.distribution = UIStackViewDistributionFill;
      panel.spacing = 4;
      panel.translatesAutoresizingMaskIntoConstraints = NO;
      return panel;
    };

  UIStackView *controls = [[UIStackView alloc] initWithArrangedSubviews:@[
    controlPanel(@"Image size", size),
    controlPanel(@"Interpolation", interpolation)
  ]];
  controls.axis = UILayoutConstraintAxisHorizontal;
  controls.alignment = UIStackViewAlignmentFill;
  controls.distribution = UIStackViewDistributionFillEqually;
  controls.spacing = 12;
  controls.translatesAutoresizingMaskIntoConstraints = NO;

  UIStackView *actions = [[UIStackView alloc] initWithArrangedSubviews:@[run, share]];
  actions.axis = UILayoutConstraintAxisHorizontal;
  actions.alignment = UIStackViewAlignmentFill;
  actions.distribution = UIStackViewDistributionFillEqually;
  actions.spacing = 12;
  actions.translatesAutoresizingMaskIntoConstraints = NO;

  UIStackView *links = nil;
  if (isPad) {
    links = [[UIStackView alloc] initWithArrangedSubviews:@[iccLink, repoLink]];
    links.axis = UILayoutConstraintAxisHorizontal;
    links.alignment = UIStackViewAlignmentFill;
    links.distribution = UIStackViewDistributionFillEqually;
    links.spacing = 12;
    links.translatesAutoresizingMaskIntoConstraints = NO;
  }

  UIStackView *(^imagePanel)(NSString *, UIImageView *) =
    ^UIStackView *(NSString *text, UIImageView *image) {
      UIStackView *panel = [[UIStackView alloc]
        initWithArrangedSubviews:@[label(text), image]];
      panel.axis = UILayoutConstraintAxisVertical;
      panel.alignment = UIStackViewAlignmentFill;
      panel.distribution = UIStackViewDistributionFill;
      panel.spacing = 6;
      panel.translatesAutoresizingMaskIntoConstraints = NO;
      return panel;
    };

  UIStackView *previewPanels = [[UIStackView alloc] initWithArrangedSubviews:@[
    imagePanel(@"Source image", source),
    imagePanel(@"Applied image", applied),
    imagePanel(@"Color delta, amplified 12x", delta)
  ]];
  previewPanels.axis = UILayoutConstraintAxisHorizontal;
  previewPanels.alignment = UIStackViewAlignmentFill;
  previewPanels.distribution = UIStackViewDistributionFillEqually;
  previewPanels.spacing = 12;
  previewPanels.translatesAutoresizingMaskIntoConstraints = NO;

  NSArray<UIView *> *arranged = isPad ? @[
    title,
    links,
    controls,
    controlPanel(@"Rendering intent", intent),
    intentNote,
    actions,
    previewPanels,
    save,
    report
  ] : @[
    logo,
    title,
    subtitle,
    iccLink,
    repoLink,
    label(@"Image size, edge pixels"),
    size,
    label(@"Interpolation"),
    interpolation,
    label(@"Rendering intent"),
    intent,
    intentNote,
    run,
    share,
    label(@"Source image"),
    source,
    label(@"Applied image"),
    applied,
    save,
    label(@"Color delta, amplified 12x"),
    delta,
    deltaNote,
    report
  ];
  UIStackView *stack = [[UIStackView alloc] initWithArrangedSubviews:arranged];
  stack.axis = UILayoutConstraintAxisVertical;
  stack.alignment = UIStackViewAlignmentFill;
  stack.distribution = UIStackViewDistributionFill;
  stack.spacing = 12;
  stack.translatesAutoresizingMaskIntoConstraints = NO;

  UIScrollView *scroll = [[UIScrollView alloc] init];
  scroll.translatesAutoresizingMaskIntoConstraints = NO;
  [scroll addSubview:stack];
  [controller.view addSubview:scroll];

  __weak UISegmentedControl *weakSize = size;
  __weak UISegmentedControl *weakInterpolation = interpolation;
  __weak UISegmentedControl *weakIntent = intent;
  __weak UILabel *weakIntentNote = intentNote;
  __weak UIImageView *weakSource = source;
  __weak UIImageView *weakApplied = applied;
  __weak UIImageView *weakDelta = delta;
  __weak UITextView *weakReport = report;
  __weak UIButton *weakRun = run;
  __weak UIButton *weakShare = share;
  __weak IccPhotoSaveView *weakSave = save;
  __weak UIViewController *weakController = controller;

  void (^runPreview)(void) = ^{
    UISegmentedControl *strongSize = weakSize;
    UISegmentedControl *strongInterpolation = weakInterpolation;
    UISegmentedControl *strongIntent = weakIntent;
    UITextView *strongReport = weakReport;
    UIButton *strongRun = weakRun;
    if (!strongSize || !strongInterpolation || !strongIntent || !strongReport ||
        !strongRun || !strongRun.enabled)
      return;
    NSUInteger edge = 256u;
    if (strongSize.selectedSegmentIndex == 0)
      edge = 128u;
    else if (strongSize.selectedSegmentIndex == 2)
      edge = 384u;
    const BOOL useTetrahedral = strongInterpolation.selectedSegmentIndex == 1;
    const auto selectedIntent = strongIntent.selectedSegmentIndex == UISegmentedControlNoSegment
      ? icUnknownIntent : static_cast<icRenderingIntent>(strongIntent.selectedSegmentIndex);
    weakSource.image = nil;
    weakApplied.image = nil;
    weakSave.image = nil;
    weakDelta.image = nil;
    weakIntentNote.text = @"Loading profile tables...";
    strongReport.text = @"Apply preview running...";
    strongRun.enabled = NO;
    strongSize.enabled = NO;
    strongInterpolation.enabled = NO;
    strongIntent.enabled = NO;
    weakShare.enabled = NO;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
      IccApplyPreviewResult *result =
        IccDevRunApplyPreview(edge, useTetrahedral, selectedIntent);
      dispatch_async(dispatch_get_main_queue(), ^{
        UIImageView *nestedSource = weakSource;
        UIImageView *nestedApplied = weakApplied;
        UIImageView *nestedDelta = weakDelta;
        UITextView *nestedReport = weakReport;
        UIButton *nestedRun = weakRun;
        if (!nestedSource || !nestedApplied || !nestedDelta ||
            !nestedReport || !nestedRun)
          return;
        nestedSource.image = result.sourceImage;
        nestedApplied.image = result.appliedImage;
        weakSave.image = result.passed ? result.appliedImage : nil;
        nestedDelta.image = result.deltaImage;
        weakIntentNote.text = result.intentSummary ?: @"See report for details.";
        nestedReport.text = result.report;
        nestedReport.contentOffset = CGPointZero;
        weakSize.enabled = YES;
        weakInterpolation.enabled = YES;
        weakIntent.enabled = YES;
        weakShare.enabled = YES;
        nestedRun.enabled = YES;
      });
    });
  };

  [run addAction:[UIAction actionWithHandler:^(__kindof UIAction *action) {
    (void)action;
    runPreview();
  }] forControlEvents:UIControlEventTouchUpInside];

  for (UISegmentedControl *control in @[size, interpolation, intent]) {
    [control addAction:[UIAction actionWithHandler:^(__kindof UIAction *action) {
      (void)action;
      runPreview();
    }] forControlEvents:UIControlEventValueChanged];
  }

  [share addAction:[UIAction actionWithHandler:^(__kindof UIAction *action) {
    (void)action;
    UITextView *strongReport = weakReport;
    UIButton *strongShare = weakShare;
    UIViewController *strongController = weakController;
    if (!strongReport || !strongShare || !strongController)
      return;
    UIActivityViewController *activity =
      [[UIActivityViewController alloc]
        initWithActivityItems:@[strongReport.text ?: @""]
        applicationActivities:nil];
    activity.popoverPresentationController.sourceView = strongShare;
    activity.popoverPresentationController.sourceRect = strongShare.bounds;
    [strongController presentViewController:activity animated:YES
                                 completion:nil];
  }] forControlEvents:UIControlEventTouchUpInside];

  UILayoutGuide *safeArea = controller.view.safeAreaLayoutGuide;
  [NSLayoutConstraint activateConstraints:@[
    [scroll.leadingAnchor constraintEqualToAnchor:safeArea.leadingAnchor],
    [scroll.trailingAnchor constraintEqualToAnchor:safeArea.trailingAnchor],
    [scroll.topAnchor constraintEqualToAnchor:safeArea.topAnchor],
    [scroll.bottomAnchor constraintEqualToAnchor:safeArea.bottomAnchor],
    [stack.leadingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.leadingAnchor
                                        constant:16],
    [stack.trailingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.trailingAnchor
                                         constant:-16],
    [stack.topAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.topAnchor
                                    constant:16],
    [stack.bottomAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.bottomAnchor
                                       constant:-16],
    [stack.widthAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.widthAnchor
                                      constant:-32],
    [intent.heightAnchor constraintGreaterThanOrEqualToConstant:36]
  ]];
  if (isPad) {
    [NSLayoutConstraint activateConstraints:@[
      [stack.heightAnchor constraintGreaterThanOrEqualToAnchor:scroll.frameLayoutGuide.heightAnchor
                                                       constant:-32],
      [links.heightAnchor constraintGreaterThanOrEqualToConstant:32],
      [controls.heightAnchor constraintGreaterThanOrEqualToConstant:58],
      [actions.heightAnchor constraintEqualToConstant:52],
      [source.heightAnchor constraintEqualToAnchor:safeArea.heightAnchor
                                        multiplier:0.25],
      [applied.heightAnchor constraintEqualToAnchor:source.heightAnchor],
      [delta.heightAnchor constraintEqualToAnchor:source.heightAnchor],
      [report.heightAnchor constraintGreaterThanOrEqualToConstant:180]
    ]];
  }
  else {
    [NSLayoutConstraint activateConstraints:@[
      [logo.heightAnchor constraintLessThanOrEqualToConstant:120],
      [logo.heightAnchor constraintGreaterThanOrEqualToConstant:72],
      [iccLink.heightAnchor constraintGreaterThanOrEqualToConstant:32],
      [repoLink.heightAnchor constraintGreaterThanOrEqualToConstant:32],
      [size.heightAnchor constraintGreaterThanOrEqualToConstant:36],
      [interpolation.heightAnchor constraintGreaterThanOrEqualToConstant:36],
      [run.heightAnchor constraintGreaterThanOrEqualToConstant:44],
      [share.heightAnchor constraintGreaterThanOrEqualToConstant:44],
      [source.heightAnchor constraintEqualToAnchor:source.widthAnchor],
      [applied.heightAnchor constraintEqualToAnchor:applied.widthAnchor],
      [delta.heightAnchor constraintEqualToAnchor:delta.widthAnchor]
    ]];
  }

  self.window.rootViewController = controller;
  [self.window makeKeyAndVisible];
  runPreview();
}
@end

@implementation IccApplyPreviewAppDelegate
- (BOOL)application:(UIApplication *)application
    didFinishLaunchingWithOptions:(NSDictionary *)launchOptions
{
  (void)application;
  (void)launchOptions;
  return YES;
}

- (UISceneConfiguration *)application:(UIApplication *)application
configurationForConnectingSceneSession:(UISceneSession *)connectingSceneSession
                               options:(UISceneConnectionOptions *)options
{
  (void)application;
  (void)options;
  UISceneConfiguration *configuration =
    [[UISceneConfiguration alloc] initWithName:@"Default Configuration"
                                   sessionRole:connectingSceneSession.role];
  configuration.delegateClass = [IccApplyPreviewSceneDelegate class];
  return configuration;
}
@end

int main(int argc, char *argv[])
{
  @autoreleasepool {
    return UIApplicationMain(argc, argv, nil,
                             NSStringFromClass([IccApplyPreviewAppDelegate class]));
  }
}
