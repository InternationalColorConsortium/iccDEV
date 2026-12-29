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
#import "ClutEditorHost.h"
#import <TargetConditionals.h>
#include "IccCmm.h"
#include "IccProfLibVer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

@implementation IccClutEditorResult
@end

static double IccDevClampUnit(double value)
{
  if (std::isnan(value))
    return 0.0;
  if (value < 0.0)
    return 0.0;
  if (value > 1.0)
    return 1.0;
  return value;
}

static icUInt8Number IccDevUnitToByte(double value)
{
  return static_cast<icUInt8Number>(IccDevClampUnit(value) * 255.0 + 0.5);
}

static icUInt32Number IccDevFnv1aByte(icUInt32Number checksum,
                                      icUInt8Number value)
{
  checksum ^= value;
  return static_cast<icUInt32Number>(
    (static_cast<icUInt64Number>(checksum) * 16777619u) & 0xffffffffu);
}

static CGColorSpaceRef IccDevCreateSrgbColorSpace()
{
  return CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
}

static size_t IccDevClutIndex(NSUInteger grid,
                              NSUInteger r,
                              NSUInteger g,
                              NSUInteger b,
                              NSUInteger c)
{
  return (((static_cast<size_t>(b) * grid + g) * grid + r) * 3u) + c;
}

static void IccDevFillDefaultSource(std::vector<icFloatNumber>& src,
                                    NSUInteger width,
                                    NSUInteger height)
{
  for (NSUInteger y = 0; y < height; ++y) {
    const icFloatNumber green =
      height > 1 ? static_cast<icFloatNumber>(y) /
                     static_cast<icFloatNumber>(height - 1) : 0.0f;
    for (NSUInteger x = 0; x < width; ++x) {
      const icFloatNumber red =
        width > 1 ? static_cast<icFloatNumber>(x) /
                      static_cast<icFloatNumber>(width - 1) : 0.0f;
      const bool checker = (((x / 24u) + (y / 24u)) & 1u) != 0u;
      const icFloatNumber blue = checker ? (1.0f - red) : (1.0f - green);
      const size_t index = (static_cast<size_t>(y) * width + x) * 3u;
      src[index + 0u] = red;
      src[index + 1u] = green;
      src[index + 2u] = blue;
    }
  }
}

static BOOL IccDevDecodeImage(UIImage *image,
                              NSUInteger& width,
                              NSUInteger& height,
                              std::vector<icFloatNumber>& src)
{
  if (!image || !image.CGImage)
    return NO;

  // UIImage draws in its oriented coordinate system, including mirrored photos.
  const CGSize size = image.size;
  if (!(size.width > 0 && size.height > 0) ||
      !std::isfinite(size.width) || !std::isfinite(size.height))
    return NO;
  const auto shortEdge = [](NSUInteger edge, CGFloat ratio) {
    const long pixels = std::lround(static_cast<CGFloat>(edge) * ratio);
    return static_cast<NSUInteger>(std::max(1L, pixels));
  };
  if (size.width > size.height)
    height = shortEdge(width, size.height / size.width);
  else
    width = shortEdge(height, size.width / size.height);

  std::vector<icUInt8Number> rgba(static_cast<size_t>(width) * height * 4u);
  CGColorSpaceRef colorSpace = IccDevCreateSrgbColorSpace();
  CGContextRef context = colorSpace ?
    CGBitmapContextCreate(rgba.data(), width, height, 8, width * 4u,
                          colorSpace,
                          kCGImageAlphaPremultipliedLast |
                            kCGBitmapByteOrder32Big) : NULL;
  if (!context) {
    if (colorSpace)
      CGColorSpaceRelease(colorSpace);
    return NO;
  }

  const CGRect bounds = CGRectMake(0.0, 0.0, static_cast<CGFloat>(width),
                                   static_cast<CGFloat>(height));
  // Give UIKit a top-left origin and composite onto opaque white before
  // dropping alpha. Premultiplied RGB alone would darken transparent edges.
  CGContextTranslateCTM(context, 0, bounds.size.height);
  CGContextScaleCTM(context, 1, -1);
  CGContextSetRGBFillColor(context, 1, 1, 1, 1);
  CGContextFillRect(context, bounds);
  CGContextSetInterpolationQuality(context, kCGInterpolationHigh);
  UIGraphicsPushContext(context);
  [image drawInRect:bounds];
  UIGraphicsPopContext();
  CGContextRelease(context);
  CGColorSpaceRelease(colorSpace);

  const size_t nPixels = static_cast<size_t>(width) * height;
  src.resize(nPixels * 3u);
  for (size_t i = 0; i < nPixels; ++i) {
    const size_t p = i * 4u;
    const size_t f = i * 3u;
    src[f + 0u] = static_cast<icFloatNumber>(rgba[p + 0u] / 255.0);
    src[f + 1u] = static_cast<icFloatNumber>(rgba[p + 1u] / 255.0);
    src[f + 2u] = static_cast<icFloatNumber>(rgba[p + 2u] / 255.0);
  }
  return YES;
}

static void IccDevEditRgb(double rgb[3],
                          double exposureStops,
                          double contrast,
                          double saturation,
                          double warmBias)
{
  // A stop doubles linear light, not the encoded sRGB channel value.
  const double gain = std::exp2(exposureStops);
  for (size_t c = 0; c < 3u; ++c) {
    double v = rgb[c];
    if (exposureStops != 0.0) {
      const double linear = gain * (v <= 0.04045 ? v / 12.92 :
        std::pow((v + 0.055) / 1.055, 2.4));
      v = linear <= 0.0031308 ? 12.92 * linear :
        1.055 * std::pow(linear, 1.0 / 2.4) - 0.055;
    }
    rgb[c] = (v - 0.5) * contrast + 0.5;
  }

  const double luma =
    rgb[0] * 0.2126 + rgb[1] * 0.7152 + rgb[2] * 0.0722;
  for (size_t c = 0; c < 3u; ++c)
    rgb[c] = luma + (rgb[c] - luma) * saturation;

  rgb[0] += warmBias * 0.075;
  rgb[1] += warmBias * 0.015;
  rgb[2] -= warmBias * 0.075;
  for (size_t c = 0; c < 3u; ++c)
    rgb[c] = IccDevClampUnit(rgb[c]);
}

static void IccDevBuildClut(std::vector<icFloatNumber>& clut,
                            NSUInteger grid,
                            double exposureStops,
                            double contrast,
                            double saturation,
                            double warmBias)
{
  for (NSUInteger b = 0; b < grid; ++b) {
    for (NSUInteger g = 0; g < grid; ++g) {
      for (NSUInteger r = 0; r < grid; ++r) {
        double rgb[3] = {
          grid > 1 ? static_cast<double>(r) / static_cast<double>(grid - 1) : 0.0,
          grid > 1 ? static_cast<double>(g) / static_cast<double>(grid - 1) : 0.0,
          grid > 1 ? static_cast<double>(b) / static_cast<double>(grid - 1) : 0.0
        };
        IccDevEditRgb(rgb, exposureStops, contrast, saturation, warmBias);
        for (NSUInteger c = 0; c < 3u; ++c)
          clut[IccDevClutIndex(grid, r, g, b, c)] =
            static_cast<icFloatNumber>(rgb[c]);
      }
    }
  }
}

static void IccDevCorner(const std::vector<icFloatNumber>& clut,
                         NSUInteger grid,
                         NSUInteger r,
                         NSUInteger g,
                         NSUInteger b,
                         double out[3])
{
  for (NSUInteger c = 0; c < 3u; ++c)
    out[c] = clut[IccDevClutIndex(grid, r, g, b, c)];
}

static void IccDevBlend(double out[3],
                        const double a[3],
                        const double b[3],
                        double t)
{
  for (NSUInteger c = 0; c < 3u; ++c)
    out[c] = a[c] + (b[c] - a[c]) * t;
}

static void IccDevEvalLinearClut(const std::vector<icFloatNumber>& clut,
                                 NSUInteger grid,
                                 const icFloatNumber in[3],
                                 icFloatNumber out[3])
{
  const double scale = static_cast<double>(grid - 1);
  const double pr = IccDevClampUnit(in[0]) * scale;
  const double pg = IccDevClampUnit(in[1]) * scale;
  const double pb = IccDevClampUnit(in[2]) * scale;
  const NSUInteger r0 = static_cast<NSUInteger>(std::floor(pr));
  const NSUInteger g0 = static_cast<NSUInteger>(std::floor(pg));
  const NSUInteger b0 = static_cast<NSUInteger>(std::floor(pb));
  const NSUInteger r1 = std::min(r0 + 1u, grid - 1u);
  const NSUInteger g1 = std::min(g0 + 1u, grid - 1u);
  const NSUInteger b1 = std::min(b0 + 1u, grid - 1u);
  const double fr = pr - static_cast<double>(r0);
  const double fg = pg - static_cast<double>(g0);
  const double fb = pb - static_cast<double>(b0);
  double c000[3], c100[3], c010[3], c110[3];
  double c001[3], c101[3], c011[3], c111[3];
  double c00[3], c10[3], c01[3], c11[3], c0[3], c1[3];
  IccDevCorner(clut, grid, r0, g0, b0, c000);
  IccDevCorner(clut, grid, r1, g0, b0, c100);
  IccDevCorner(clut, grid, r0, g1, b0, c010);
  IccDevCorner(clut, grid, r1, g1, b0, c110);
  IccDevCorner(clut, grid, r0, g0, b1, c001);
  IccDevCorner(clut, grid, r1, g0, b1, c101);
  IccDevCorner(clut, grid, r0, g1, b1, c011);
  IccDevCorner(clut, grid, r1, g1, b1, c111);
  IccDevBlend(c00, c000, c100, fr);
  IccDevBlend(c10, c010, c110, fr);
  IccDevBlend(c01, c001, c101, fr);
  IccDevBlend(c11, c011, c111, fr);
  IccDevBlend(c0, c00, c10, fg);
  IccDevBlend(c1, c01, c11, fg);
  IccDevBlend(c0, c0, c1, fb);
  for (NSUInteger c = 0; c < 3u; ++c)
    out[c] = static_cast<icFloatNumber>(IccDevClampUnit(c0[c]));
}

static void IccDevEvalTetraClut(const std::vector<icFloatNumber>& clut,
                                NSUInteger grid,
                                const icFloatNumber in[3],
                                icFloatNumber out[3])
{
  const double scale = static_cast<double>(grid - 1);
  const double pr = IccDevClampUnit(in[0]) * scale;
  const double pg = IccDevClampUnit(in[1]) * scale;
  const double pb = IccDevClampUnit(in[2]) * scale;
  const NSUInteger r0 = static_cast<NSUInteger>(std::floor(pr));
  const NSUInteger g0 = static_cast<NSUInteger>(std::floor(pg));
  const NSUInteger b0 = static_cast<NSUInteger>(std::floor(pb));
  const NSUInteger r1 = std::min(r0 + 1u, grid - 1u);
  const NSUInteger g1 = std::min(g0 + 1u, grid - 1u);
  const NSUInteger b1 = std::min(b0 + 1u, grid - 1u);
  const double fr = pr - static_cast<double>(r0);
  const double fg = pg - static_cast<double>(g0);
  const double fb = pb - static_cast<double>(b0);
  double c000[3], c100[3], c010[3], c110[3];
  double c001[3], c101[3], c011[3], c111[3];
  IccDevCorner(clut, grid, r0, g0, b0, c000);
  IccDevCorner(clut, grid, r1, g0, b0, c100);
  IccDevCorner(clut, grid, r0, g1, b0, c010);
  IccDevCorner(clut, grid, r1, g1, b0, c110);
  IccDevCorner(clut, grid, r0, g0, b1, c001);
  IccDevCorner(clut, grid, r1, g0, b1, c101);
  IccDevCorner(clut, grid, r0, g1, b1, c011);
  IccDevCorner(clut, grid, r1, g1, b1, c111);

  for (NSUInteger c = 0; c < 3u; ++c) {
    double value = c000[c];
    if (fr >= fg) {
      if (fg >= fb) {
        value += fr * (c100[c] - c000[c]);
        value += fg * (c110[c] - c100[c]);
        value += fb * (c111[c] - c110[c]);
      }
      else if (fr >= fb) {
        value += fr * (c100[c] - c000[c]);
        value += fb * (c101[c] - c100[c]);
        value += fg * (c111[c] - c101[c]);
      }
      else {
        value += fb * (c001[c] - c000[c]);
        value += fr * (c101[c] - c001[c]);
        value += fg * (c111[c] - c101[c]);
      }
    }
    else {
      if (fr >= fb) {
        value += fg * (c010[c] - c000[c]);
        value += fr * (c110[c] - c010[c]);
        value += fb * (c111[c] - c110[c]);
      }
      else if (fg >= fb) {
        value += fg * (c010[c] - c000[c]);
        value += fb * (c011[c] - c010[c]);
        value += fr * (c111[c] - c011[c]);
      }
      else {
        value += fb * (c001[c] - c000[c]);
        value += fg * (c011[c] - c001[c]);
        value += fr * (c111[c] - c011[c]);
      }
    }
    out[c] = static_cast<icFloatNumber>(IccDevClampUnit(value));
  }
}

static UIImage *IccDevMakeImage(const std::vector<icFloatNumber>& rgb,
                                NSUInteger width,
                                NSUInteger height)
{
  std::vector<icUInt8Number> rgba(static_cast<size_t>(width) * height * 4u);
  const size_t nPixels = static_cast<size_t>(width) * height;
  for (size_t i = 0; i < nPixels; ++i) {
    const size_t f = i * 3u;
    const size_t p = i * 4u;
    rgba[p + 0u] = IccDevUnitToByte(rgb[f + 0u]);
    rgba[p + 1u] = IccDevUnitToByte(rgb[f + 1u]);
    rgba[p + 2u] = IccDevUnitToByte(rgb[f + 2u]);
    rgba[p + 3u] = 255u;
  }

  NSData *data = [NSData dataWithBytes:rgba.data() length:rgba.size()];
  CGDataProviderRef provider =
    CGDataProviderCreateWithCFData((__bridge CFDataRef)data);
  CGColorSpaceRef colorSpace = IccDevCreateSrgbColorSpace();
  if (!provider || !colorSpace) {
    if (colorSpace)
      CGColorSpaceRelease(colorSpace);
    if (provider)
      CGDataProviderRelease(provider);
    return nil;
  }
  CGImageRef image = CGImageCreate(width, height, 8, 32, width * 4u,
                                   colorSpace,
                                   kCGBitmapByteOrder32Big |
                                     kCGImageAlphaPremultipliedLast,
                                   provider, NULL, false,
                                   kCGRenderingIntentDefault);
  UIImage *result = image ? [UIImage imageWithCGImage:image] : nil;
  if (image)
    CGImageRelease(image);
  CGColorSpaceRelease(colorSpace);
  CGDataProviderRelease(provider);
  return result;
}

static void IccDevApplyClut(const std::vector<icFloatNumber>& clut,
                            NSUInteger grid,
                            BOOL useTetrahedral,
                            const std::vector<icFloatNumber>& managed,
                            std::vector<icFloatNumber>& edited)
{
  const size_t nPixels = managed.size() / 3u;
  for (size_t i = 0; i < nPixels; ++i) {
    const size_t f = i * 3u;
    if (useTetrahedral)
      IccDevEvalTetraClut(clut, grid, &managed[f], &edited[f]);
    else
      IccDevEvalLinearClut(clut, grid, &managed[f], &edited[f]);
  }
}

struct IccDevEditMetrics {
  double mean = 0.0;
  double peak = 0.0;
  double meanRGB8 = 0.0;
  int peakRGB8 = 0;
  icUInt32Number checksum = 2166136261u;
};

static IccDevEditMetrics IccDevMeasureEdit(const std::vector<icFloatNumber>& managed,
                                           const std::vector<icFloatNumber>& edited,
                                           std::vector<icFloatNumber>& delta)
{
  IccDevEditMetrics metrics;
  double sum = 0.0;
  double sumRGB8 = 0.0;
  for (size_t i = 0; i < managed.size(); ++i) {
    const double difference = std::fabs(static_cast<double>(edited[i] - managed[i]));
    sum += difference;
    metrics.peak = std::max(metrics.peak, difference);
    delta[i] = static_cast<icFloatNumber>(IccDevClampUnit(difference * 8.0));

    // Match the exported PNGs by quantizing each endpoint before subtraction.
    const auto value = IccDevUnitToByte(edited[i]);
    const int differenceRGB8 = std::abs(value - IccDevUnitToByte(managed[i]));
    sumRGB8 += differenceRGB8;
    metrics.peakRGB8 = std::max(metrics.peakRGB8, differenceRGB8);
    metrics.checksum = IccDevFnv1aByte(metrics.checksum, value);
  }
  if (!managed.empty()) {
    const double samples = static_cast<double>(managed.size());
    metrics.mean = sum / samples;
    metrics.meanRGB8 = sumRGB8 / samples;
  }
  return metrics;
}

void IccDevFinishClutEditor(IccClutEditorResult *result)
{
  std::printf("ICCDEV_CLUTEDITOR_TESTS %s\n",
              result.passed ? "PASS" : "FAIL");
  std::fflush(stdout);
  if ([[NSProcessInfo processInfo].arguments containsObject:@"--exit-after-tests"])
    std::exit(result.passed ? 0 : 1);
}

BOOL IccDevPersistClutEditorReport(IccClutEditorResult *result,
                                   NSString **failure)
{
  NSFileManager *fileManager = [NSFileManager defaultManager];
  NSURL *documents = [[fileManager
    URLsForDirectory:NSDocumentDirectory inDomains:NSUserDomainMask] firstObject];
  NSURL *reportURL = documents
    ? [documents URLByAppendingPathComponent:@"clut-editor-report.json"] : nil;
  NSURL *previewURL = [documents URLByAppendingPathComponent:@"clut-editor-edited.png"];
  NSError *error = nil;
  if (!reportURL || !previewURL) {
    if (failure)
      *failure = @"resolve Documents/clut-editor-report.json";
    return NO;
  }
  for (NSURL *url in @[reportURL, previewURL]) {
    if ([fileManager fileExistsAtPath:url.path] &&
        ![fileManager removeItemAtURL:url error:&error]) {
      if (failure) {
        NSString *detail = error.localizedDescription;
        *failure = [NSString stringWithFormat:@"remove stale device results: %@",
          detail ? detail : @"remove failed"];
      }
      return NO;
    }
  }
  if (!result.jsonReport)
    return YES;

  NSData *json = [NSJSONSerialization dataWithJSONObject:result.jsonReport
                                                 options:NSJSONWritingPrettyPrinted
                                                   error:&error];
  if (!json) {
    if (failure) {
      *failure = [NSString stringWithFormat:@"serialize device results: %@",
        error ? error.localizedDescription : @"serialize failed"];
    }
    return NO;
  }
  // This diagnostic export must never copy a photo into Documents.
  const BOOL exportPreview = result.passed && [result.jsonReport[@"selectedImage"] isEqual:@NO] &&
    [[NSProcessInfo processInfo].arguments containsObject:@"--export-preview"];
  if (exportPreview) {
    NSData *png = UIImagePNGRepresentation(result.editedImage);
    UIImage *decoded = png ? [UIImage imageWithData:png] : nil;
    NSUInteger width = [result.jsonReport[@"width"] unsignedIntegerValue];
    NSUInteger height = [result.jsonReport[@"height"] unsignedIntegerValue];
    std::vector<icFloatNumber> pixels;
    if (!decoded.CGImage || CGImageGetWidth(decoded.CGImage) != width ||
        CGImageGetHeight(decoded.CGImage) != height ||
        !IccDevDecodeImage(decoded, width, height, pixels)) {
      if (failure)
        *failure = @"could not decode the edited PNG";
      return NO;
    }
    icUInt32Number checksum = 2166136261u;
    for (auto sample : pixels)
      checksum = IccDevFnv1aByte(checksum, IccDevUnitToByte(sample));
    NSString *hash = [NSString stringWithFormat:@"0x%08x", checksum];
    if (![hash isEqual:result.jsonReport[@"checksum"]] ||
        ![png writeToURL:previewURL options:NSDataWritingAtomic error:&error]) {
      if (failure) {
        NSString *detail = error.localizedDescription;
        *failure = detail ? detail : @"edited PNG checksum mismatch";
      }
      return NO;
    }
  }
  if (![json writeToURL:reportURL options:NSDataWritingAtomic error:&error]) {
    if (exportPreview)
      [fileManager removeItemAtURL:previewURL error:NULL];
    if (failure) {
      *failure = [NSString stringWithFormat:@"write device results: %@",
        error ? error.localizedDescription : @"write failed"];
    }
    return NO;
  }
  return YES;
}

IccClutEditorResult *IccDevRunClutEditor(UIImage *selectedImage,
                                         NSUInteger edgePixels,
                                         NSUInteger gridPoints,
                                         double exposureStops,
                                         double contrast,
                                         double saturation,
                                         double warmBias,
                                         BOOL useTetrahedral)
{
  @autoreleasepool {
    IccClutEditorResult *result = [[IccClutEditorResult alloc] init];
    result.passed = NO;
    if (edgePixels < 96u)
      edgePixels = 96u;
    if (edgePixels > 512u)
      edgePixels = 512u;
    if (gridPoints < 3u)
      gridPoints = 3u;
    if (gridPoints > 33u)
      gridPoints = 33u;

    NSOperatingSystemVersion os =
      [NSProcessInfo processInfo].operatingSystemVersion;
    NSDateFormatter *formatter = [[NSDateFormatter alloc] init];
    formatter.dateStyle = NSDateFormatterMediumStyle;
    formatter.timeStyle = NSDateFormatterMediumStyle;
    NSString *runDate = [formatter stringFromDate:[NSDate date]];
    NSDictionary *info = [[NSBundle mainBundle] infoDictionary];
    NSString *shortVersion = info[@"CFBundleShortVersionString"];
    NSString *buildVersion = info[@"CFBundleVersion"];
    NSString *interpName = useTetrahedral ? @"tetrahedral" : @"linear";
#if TARGET_OS_MACCATALYST
    NSString *platformName = @"Mac Catalyst";
#else
    NSString *platformName = @"iOS";
#endif
    NSMutableString *report = [NSMutableString stringWithFormat:
      @"ICCDEV CLUT EDITOR\n"
       "Profile and 3D LUT %@ POC\n"
       "==========================\n\n"
       "Run: %@\n"
       "App: %@ (%@)\n"
       "ICC: https://www.color.org/\n"
       "Repo: https://github.com/InternationalColorConsortium/iccDEV\n"
       "Library: IccProfLib %s\n"
       "Platform: %@ %ld.%ld.%ld\n\n",
      platformName, runDate, shortVersion ? shortVersion : @"unknown",
      buildVersion ? buildVersion : @"unknown", ICCPROFLIBVER,
      platformName,
      static_cast<long>(os.majorVersion), static_cast<long>(os.minorVersion),
      static_cast<long>(os.patchVersion)];

    NSUInteger width = edgePixels, height = edgePixels;
    std::vector<icFloatNumber> src;
    if (selectedImage) {
      if (!IccDevDecodeImage(selectedImage, width, height, src)) {
        [report appendString:@"FAIL Unable to decode the selected image. Choose a different photo.\n"];
        result.report = report;
        return result;
      }
    }
    else {
      src.resize(static_cast<size_t>(width) * height * 3u);
      IccDevFillDefaultSource(src, width, height);
    }
    const size_t nPixels = static_cast<size_t>(width) * height;

    NSString *srcPath =
      [[NSBundle mainBundle] pathForResource:@"sRGB_v4_ICC_preference"
                                      ofType:@"icc"];
    NSString *dstPath =
      [[NSBundle mainBundle] pathForResource:@"sRGB_D65_MAT" ofType:@"icc"];
    if (!srcPath || !dstPath) {
      [report appendString:@"FAIL\n\nBundled RGB fixtures not found.\n"];
      result.report = report;
      return result;
    }

    const icXformInterp cmmInterpolation = icInterpLinear;
    CIccCmm cmm(icSigRgbData, icSigRgbData, true);
    icStatusCMM status =
      cmm.AddXform(srcPath.fileSystemRepresentation, icRelativeColorimetric,
                   cmmInterpolation);
    if (status == icCmmStatOk) {
      status =
        cmm.AddXform(dstPath.fileSystemRepresentation, icRelativeColorimetric,
                     cmmInterpolation);
    }
    if (status == icCmmStatOk)
      status = cmm.Begin();
    if (status != icCmmStatOk) {
      [report appendFormat:@"FAIL\n\nBuild RGB editor CMM: %s\n",
        CIccCmm::GetStatusText(status)];
      result.report = report;
      return result;
    }

    // The matrix profile is not the Apple sRGB profile used by the images.
    // Return to that exact profile before evaluating the editable sRGB LUT.
    CGColorSpaceRef space = IccDevCreateSrgbColorSpace();
    NSData *profile = space ? CFBridgingRelease(CGColorSpaceCopyICCData(space)) : nil;
    if (space)
      CGColorSpaceRelease(space);
    if (!profile.length || profile.length > UINT32_MAX) {
      [report appendString:@"FAIL Could not load the sRGB display profile.\n"];
      result.report = report;
      return result;
    }
    __attribute__((objc_precise_lifetime)) NSMutableData *displayICC = [profile mutableCopy];
    CIccCmm display(icSigRgbData, icSigRgbData, true);
    status = display.AddXform(dstPath.fileSystemRepresentation, icRelativeColorimetric,
                              cmmInterpolation);
    if (status == icCmmStatOk)
      status = display.AddXform(static_cast<icUInt8Number *>(displayICC.mutableBytes),
                                static_cast<icUInt32Number>(displayICC.length),
                                icRelativeColorimetric, cmmInterpolation);
    if (status == icCmmStatOk)
      status = display.Begin();
    if (status != icCmmStatOk) {
      [report appendFormat:@"FAIL Build display CMM: %s\n", CIccCmm::GetStatusText(status)];
      result.report = report;
      return result;
    }
    if (cmm.GetSourceSamples() != 3 || cmm.GetDestSamples() != 3 ||
        display.GetSourceSamples() != 3 || display.GetDestSamples() != 3) {
      [report appendString:@"FAIL Expected three-channel RGB transforms.\n"];
      result.report = report;
      return result;
    }
    std::vector<icFloatNumber> matrix(nPixels * 3u), managed(nPixels * 3u);
    status = cmm.Apply(matrix.data(), src.data(), static_cast<icUInt32Number>(nPixels));
    if (status == icCmmStatOk &&
        !std::all_of(matrix.begin(), matrix.end(), [](icFloatNumber v) { return std::isfinite(v); })) {
      [report appendString:@"FAIL Non-finite RGB sample before display conversion.\n"];
      result.report = report;
      return result;
    }
    if (status == icCmmStatOk)
      status = display.Apply(managed.data(), matrix.data(), static_cast<icUInt32Number>(nPixels));
    if (status != icCmmStatOk) {
      [report appendFormat:@"FAIL\n\nApply RGB editor CMM: %s\n",
        CIccCmm::GetStatusText(status)];
      result.report = report;
      return result;
    }

    // Compare edits with the same displayable range the LUT receives.
    for (auto& sample : managed) {
      if (!std::isfinite(sample)) {
        [report appendString:@"FAIL Non-finite display RGB sample.\n"];
        result.report = report;
        return result;
      }
      sample = static_cast<icFloatNumber>(IccDevClampUnit(sample));
    }

    std::vector<icFloatNumber> adjusted;
    std::vector<icFloatNumber> delta(nPixels * 3u);
    const bool neutral = exposureStops == 0.0 && contrast == 1.0 &&
                         saturation == 1.0 && warmBias == 0.0;
    if (!neutral) {
      std::vector<icFloatNumber> clut(
        static_cast<size_t>(gridPoints) * gridPoints * gridPoints * 3u);
      IccDevBuildClut(clut, gridPoints, exposureStops, contrast, saturation,
                      warmBias);
      adjusted.resize(managed.size());
      IccDevApplyClut(clut, gridPoints, useTetrahedral, managed, adjusted);
    }

    const auto& edited = neutral ? managed : adjusted;
    const auto metrics = IccDevMeasureEdit(managed, edited, delta);
    result.sourceImage = IccDevMakeImage(src, width, height);
    result.managedImage = IccDevMakeImage(managed, width, height);
    result.editedImage = neutral ? result.managedImage : IccDevMakeImage(edited, width, height);
    result.deltaImage = IccDevMakeImage(delta, width, height);
    result.passed =
      result.sourceImage != nil && result.managedImage != nil &&
      result.editedImage != nil && result.deltaImage != nil;

    NSDictionary *jsonReport = @{
      @"passed": @(result.passed),
      @"edgePixels": @(edgePixels),
      @"width": @(width),
      @"height": @(height),
      @"selectedImage": @(selectedImage != nil),
      @"platform": platformName,
      @"profileChain": @"sRGB_v4_ICC_preference.icc -> sRGB_D65_MAT.icc",
      @"displayConversion": @"sRGB_D65_MAT.icc -> Apple sRGB (relative)",
      @"renderingIntent": @"relative colorimetric",
      @"cmmInterpolation": @"linear",
      @"clutGridPoints": @(gridPoints),
      @"clutInterpolation": interpName,
      @"clutBypassed": @(neutral),
      @"exposureStops": @(exposureStops),
      @"contrast": @(contrast),
      @"saturation": @(saturation),
      @"warmBias": @(warmBias),
      @"meanChannelDelta": @(metrics.mean),
      @"maxChannelDelta": @(metrics.peak),
      @"meanChannelDeltaRGB8": @(metrics.meanRGB8),
      @"maxChannelDeltaRGB8": @(metrics.peakRGB8),
      @"checksum": [NSString stringWithFormat:@"0x%08x", metrics.checksum],
      @"libraryVersion": @ICCPROFLIBVER
    };
    result.jsonReport = jsonReport;

    [report appendFormat:
      @"%@\n\n"
       "Input image: %@\n"
       "Profile chain: sRGB_v4_ICC_preference.icc -> sRGB_D65_MAT.icc\n"
       "Display before edit: sRGB_D65_MAT.icc -> Apple sRGB\n"
       "Intent: relative colorimetric\n"
       "CMM interpolation: linear (fixed)\n"
       "CLUT grid: %lu points per axis\n"
       "CLUT interpolation: %@%@\n"
       "Exposure: %.3f stops (linear light)\n"
       "Contrast: %.3f\n"
       "Saturation: %.3f\n"
       "Warm bias: %.3f\n"
       "Preview image: %lux%lu RGB\n\n"
       "Managed vs edited (before 8x amplification)\n"
       "Channel delta (0-1): mean %.9f, max %.9f\n"
       "RGB8 delta (0-255): mean %.6f, max %d\n"
       "Edited checksum:    0x%08x\n",
      result.passed ? @"PASS" : @"FAIL",
      selectedImage ? @"photo library selection (on white)" : @"bundled generated default",
      static_cast<unsigned long>(gridPoints), interpName,
      neutral ? @" (neutral edit bypassed)" : @"", exposureStops,
      contrast, saturation, warmBias, static_cast<unsigned long>(width),
      static_cast<unsigned long>(height), metrics.mean, metrics.peak,
      metrics.meanRGB8, metrics.peakRGB8, metrics.checksum];
    result.report = report;
    return result;
  }
}
