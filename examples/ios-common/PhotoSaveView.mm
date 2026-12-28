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
#import "PhotoSaveView.h"
#import <Photos/Photos.h>

@implementation IccPhotoSaveView {
  NSString *_panelName;
  UIButton *_button;
  UILabel *_status;
  BOOL _saving;
}

- (instancetype)initWithPanelName:(NSString *)name
{
  self = [super initWithFrame:CGRectZero];
  if (!self)
    return nil;
  _panelName = [name copy];
  self.axis = UILayoutConstraintAxisVertical;
  self.spacing = 4;
  self.translatesAutoresizingMaskIntoConstraints = NO;

  _button = [UIButton buttonWithType:UIButtonTypeSystem];
  UIButtonConfiguration *config = [UIButtonConfiguration tintedButtonConfiguration];
  config.title = @"Save to Photos";
  config.subtitle = [NSString stringWithFormat:@"%@ preview (sRGB PNG)", name.capitalizedString];
  config.image = [UIImage systemImageNamed:@"square.and.arrow.down"];
  config.imagePadding = 8;
  _button.configuration = config;
  _button.accessibilityLabel = config.title;
  _button.accessibilityHint = [NSString stringWithFormat:
    @"Saves the %@ preview as an sRGB PNG.", name];
  _button.enabled = NO;
  [_button addTarget:self action:@selector(saveToPhotos)
    forControlEvents:UIControlEventTouchUpInside];
  [_button.heightAnchor constraintGreaterThanOrEqualToConstant:44].active = YES;
  [self addArrangedSubview:_button];

  _status = [[UILabel alloc] init];
  _status.font = [UIFont preferredFontForTextStyle:UIFontTextStyleFootnote];
  _status.adjustsFontForContentSizeCategory = YES;
  _status.numberOfLines = 0;
  _status.textAlignment = NSTextAlignmentCenter;
  _status.hidden = YES;
  [self addArrangedSubview:_status];
  return self;
}

- (void)setImage:(UIImage *)image
{
  _image = image;
  _button.enabled = image && !_saving;
  if (!image && !_saving)
    _status.hidden = YES;
}

- (void)saveToPhotos
{
  UIImage *snapshot = self.image;
  if (!snapshot || _saving)
    return;
  _saving = YES;
  _button.enabled = NO;
  _status.hidden = NO;
  _status.text = @"Saving to Photos...";

  void (^finish)(NSString *) = ^(NSString *failure) {
    dispatch_async(dispatch_get_main_queue(), ^{
      self->_saving = NO;
      self->_button.enabled = self.image != nil;
      self->_status.text = failure ? failure : [NSString stringWithFormat:
        @"Saved the %@%@ preview to Photos as an sRGB PNG.",
        self.image == snapshot ? @"" : @"previous ", self->_panelName];
      UIAccessibilityPostNotification(UIAccessibilityAnnouncementNotification,
                                      self->_status.text);
    });
  };

  // Keep the selected preview even if another edit completes during authorization.
  NSString *filename = [NSString stringWithFormat:@"icc-%@.png", _panelName];
  [PHPhotoLibrary requestAuthorizationForAccessLevel:PHAccessLevelAddOnly
    handler:^(PHAuthorizationStatus status) {
      if (status == PHAuthorizationStatusRestricted) {
        finish(@"This device restricts adding images to Photos.");
        return;
      }
      if (status != PHAuthorizationStatusAuthorized && status != PHAuthorizationStatusLimited) {
        finish(@"Photo not saved. Allow this app to add photos in Settings and try again.");
        return;
      }
      dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        @autoreleasepool {
          NSData *png = UIImagePNGRepresentation(snapshot);
          if (!png.length) {
            finish(@"Could not encode the preview as PNG.");
            return;
          }
          [[PHPhotoLibrary sharedPhotoLibrary] performChanges:^{
            PHAssetResourceCreationOptions *options = [[PHAssetResourceCreationOptions alloc] init];
            options.originalFilename = filename;
            options.uniformTypeIdentifier = @"public.png";
            [[PHAssetCreationRequest creationRequestForAsset]
              addResourceWithType:PHAssetResourceTypePhoto data:png options:options];
          } completionHandler:^(BOOL success, NSError *error) {
            NSString *detail = error.localizedDescription;
            finish(success ? nil : [NSString stringWithFormat:@"Photo not saved. %@",
              detail ? detail : @"Photos could not add the PNG."]);
          }];
        }
      });
    }];
}
@end
