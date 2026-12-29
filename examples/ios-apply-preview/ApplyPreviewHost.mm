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
#import "ApplyPreviewHost.h"
#include "IccCmm.h"
#include "IccProfile.h"
#include "IccProfLibVer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

@implementation IccApplyPreviewResult
@end

static NSString *IccDevIntentName(icRenderingIntent intent)
{
  switch (intent) {
  case icPerceptual: return @"perceptual";
  case icRelativeColorimetric: return @"relative colorimetric";
  case icSaturation: return @"saturation";
  case icAbsoluteColorimetric: return @"absolute colorimetric";
  default: return nil;
  }
}

// The bundled pair uses one lazily loaded A2B and one B2A table. A requested
// intent is not necessarily the index of the table that the CMM selected.
static NSString *IccDevPreviewTable(const CIccXform *xform)
{
  if (!xform || !xform->GetProfile())
    return @"unknown";
  const icSignature first = xform->IsInput() ? icSigAToB0Tag : icSigBToA0Tag;
  NSString *name = nil;
  for (const auto &entry : xform->GetProfile()->m_Tags) {
    const icSignature sig = entry.TagInfo.sig;
    if (!entry.pTag || sig < first || sig > first + 3)
      continue;
    if (name)
      return @"multiple tables";
    name = [NSString stringWithFormat:@"%@%u", xform->IsInput() ? @"A2B" : @"B2A",
            static_cast<unsigned>(sig - first)];
  }
  return name ? name : @"unknown";
}

static icUInt8Number IccDevUnitToByte(icFloatNumber value)
{
  if (std::isnan(value))
    return 0;
  if (value < 0.0f)
    return 0;
  if (value > 1.0f)
    return 255;
  return static_cast<icUInt8Number>(value * 255.0f + 0.5f);
}

static icUInt32Number IccDevFnv1aByte(icUInt32Number checksum,
                                      icUInt8Number value)
{
  checksum ^= value;
  return static_cast<icUInt32Number>(
    (static_cast<icUInt64Number>(checksum) * 16777619u) & 0xffffffffu);
}

static UIImage *IccDevMakeImage(const std::vector<icUInt8Number>& rgba,
                                NSUInteger width,
                                NSUInteger height)
{
  NSData *data = [NSData dataWithBytes:rgba.data() length:rgba.size()];
  CGDataProviderRef provider =
    CGDataProviderCreateWithCFData((__bridge CFDataRef)data);
  CGColorSpaceRef colorSpace = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
  if (!provider || !colorSpace) {
    if (colorSpace)
      CGColorSpaceRelease(colorSpace);
    if (provider)
      CGDataProviderRelease(provider);
    return nil;
  }
  CGImageRef image = CGImageCreate(width, height, 8, 32, width * 4, colorSpace,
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

static void IccDevFillPreviewSource(std::vector<icFloatNumber>& src,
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
      const bool checker = (((x / 32u) + (y / 32u)) & 1u) != 0u;
      const icFloatNumber blue = checker ? (1.0f - red) : (1.0f - green);
      const size_t index = (static_cast<size_t>(y) * width + x) * 3u;
      src[index + 0u] = red;
      src[index + 1u] = green;
      src[index + 2u] = blue;
    }
  }
}

static bool IccDevVerifyPreviewPNG(NSData *png, NSUInteger edge,
                                   const std::vector<icUInt8Number>& applied)
{
  UIImage *decoded = png ? [UIImage imageWithData:png] : nil;
  CGImageRef image = decoded.CGImage;
  if (!image || CGImageGetWidth(image) != edge || CGImageGetHeight(image) != edge)
    return false;
  std::vector<icUInt8Number> bytes(applied.size());
  CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
  if (!space)
    return false;
  CGContextRef context = CGBitmapContextCreate(bytes.data(), edge, edge, 8, edge * 4, space,
    kCGBitmapByteOrder32Big | kCGImageAlphaPremultipliedLast);
  CGColorSpaceRelease(space);
  if (!context)
    return false;
  const CGFloat side = static_cast<CGFloat>(edge);
  CGContextDrawImage(context, CGRectMake(0, 0, side, side), decoded.CGImage);
  CGContextRelease(context);
  return bytes == applied;
}

static void IccDevEncodeImages(const std::vector<icFloatNumber>& src,
                               const std::vector<icFloatNumber>& dst,
                               std::vector<icUInt8Number>& srcRgba,
                               std::vector<icUInt8Number>& dstRgba,
                               std::vector<icUInt8Number>& deltaRgba,
                               double& meanDelta,
                               double& maxDelta,
                               icUInt32Number& checksum)
{
  checksum = 2166136261u;
  double sumChannelDelta = 0.0;
  maxDelta = 0.0;
  const size_t nPixels = src.size() / 3u;

  for (size_t i = 0; i < nPixels; ++i) {
    const size_t f = i * 3u;
    const size_t p = i * 4u;
    for (size_t c = 0; c < 3u; ++c) {
      const icUInt8Number srcByte = IccDevUnitToByte(src[f + c]);
      const icUInt8Number dstByte = IccDevUnitToByte(dst[f + c]);
      srcRgba[p + c] = srcByte;
      dstRgba[p + c] = dstByte;
      const int channelDelta = std::abs(int(dstByte) - int(srcByte));
      deltaRgba[p + c] = static_cast<icUInt8Number>(std::min(255, channelDelta * 12));
      checksum = IccDevFnv1aByte(checksum, dstByte);
      sumChannelDelta += channelDelta;
      maxDelta = std::max(maxDelta, static_cast<double>(channelDelta));
    }
    srcRgba[p + 3u] = 255;
    dstRgba[p + 3u] = 255;
    deltaRgba[p + 3u] = 255;
  }

  meanDelta = nPixels ?
    sumChannelDelta / (static_cast<double>(nPixels) * 3.0) : 0.0;
}

static void IccDevFinishApplyPreview(IccApplyPreviewResult *result)
{
  std::printf("ICCDEV_APPLYPREVIEW_TESTS %s\n",
              result.passed ? "PASS" : "FAIL");
  std::fflush(stdout);
  if ([[NSProcessInfo processInfo].arguments containsObject:@"--exit-after-tests"])
    std::exit(result.passed ? 0 : 1);
}

IccApplyPreviewResult *IccDevRunApplyPreview(NSUInteger edgePixels,
                                             BOOL useTetrahedral,
                                             icRenderingIntent intent)
{
  @autoreleasepool {
    IccApplyPreviewResult *result = [[IccApplyPreviewResult alloc] init];
    result.passed = NO;
    if (edgePixels < 32u)
      edgePixels = 32u;
    if (edgePixels > 512u)
      edgePixels = 512u;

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
    NSMutableString *report = [NSMutableString stringWithFormat:
      @"ICCDEV APPLY PREVIEW\n"
       "iccApplyProfiles-inspired iOS POC\n"
       "=================================\n\n"
       "Run: %@\n"
       "App: %@ (%@)\n"
       "ICC: https://www.color.org/\n"
       "Repo: https://github.com/InternationalColorConsortium/iccDEV\n"
       "Library: IccProfLib %s\n"
       "Platform: iOS %ld.%ld.%ld\n\n",
      runDate, shortVersion ? shortVersion : @"unknown",
      buildVersion ? buildVersion : @"unknown", ICCPROFLIBVER,
      static_cast<long>(os.majorVersion), static_cast<long>(os.minorVersion),
      static_cast<long>(os.patchVersion)];

    NSFileManager *fileManager = [NSFileManager defaultManager];
    NSURL *documents = [[fileManager
      URLsForDirectory:NSDocumentDirectory inDomains:NSUserDomainMask] firstObject];
    NSURL *reportURL = [documents URLByAppendingPathComponent:@"apply-preview-report.json"];
    const BOOL exportPreview = [[NSProcessInfo processInfo].arguments containsObject:@"--export-preview"];
    NSURL *pngURL = [documents URLByAppendingPathComponent:@"apply-preview.png"];
    NSError *error = nil;
    if (!reportURL || ([fileManager fileExistsAtPath:reportURL.path] &&
                       ![fileManager removeItemAtURL:reportURL error:&error]) ||
        ([fileManager fileExistsAtPath:pngURL.path] &&
         ![fileManager removeItemAtURL:pngURL error:&error])) {
      NSString *detail = error.localizedDescription;
      [report appendFormat:@"FAIL Prepare report: %@\n",
        detail ? detail : @"Could not resolve Documents directory."];
      result.report = report;
      IccDevFinishApplyPreview(result);
      return result;
    }
    NSString *intentName = IccDevIntentName(intent);
    if (!intentName) {
      [report appendString:@"FAIL Unknown rendering intent.\n"];
      result.report = report;
      IccDevFinishApplyPreview(result);
      return result;
    }

    NSString *srcPath =
      [[NSBundle mainBundle] pathForResource:@"sRGB_v4_ICC_preference"
                                      ofType:@"icc"];
    NSString *dstPath =
      [[NSBundle mainBundle] pathForResource:@"sRGB_D65_MAT" ofType:@"icc"];
    if (!srcPath || !dstPath) {
      [report appendString:@"FAIL\n\nBundled RGB fixtures not found.\n"];
      result.report = report;
      IccDevFinishApplyPreview(result);
      return result;
    }

    const icXformInterp interpolation =
      useTetrahedral ? icInterpTetrahedral : icInterpLinear;
    CIccCmm cmm(icSigRgbData, icSigRgbData, true);
    icStatusCMM status =
      cmm.AddXform(srcPath.fileSystemRepresentation, intent, interpolation);
    if (status == icCmmStatOk) {
      status = cmm.AddXform(dstPath.fileSystemRepresentation, intent, interpolation);
    }
    if (status == icCmmStatOk)
      status = cmm.Begin();
    if (status != icCmmStatOk) {
      [report appendFormat:@"FAIL\n\nBuild RGB preview CMM: %s\n",
        CIccCmm::GetStatusText(status)];
      result.report = report;
      IccDevFinishApplyPreview(result);
      return result;
    }

    // The proof device's RGB values are not Apple sRGB. Convert them back
    // before displaying or measuring, without clipping intermediate values.
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    NSData *profile = space ? CFBridgingRelease(CGColorSpaceCopyICCData(space)) : nil;
    if (space)
      CGColorSpaceRelease(space);
    if (!profile.length || profile.length > UINT32_MAX) {
      [report appendString:@"FAIL Could not load the sRGB display profile.\n"];
      result.report = report;
      IccDevFinishApplyPreview(result);
      return result;
    }
    __attribute__((objc_precise_lifetime)) NSMutableData *displayICC = [profile mutableCopy];
    CIccCmm display(icSigRgbData, icSigRgbData, true);
    status = display.AddXform(dstPath.fileSystemRepresentation, icRelativeColorimetric, interpolation);
    if (status == icCmmStatOk)
      status = display.AddXform(static_cast<icUInt8Number *>(displayICC.mutableBytes),
                                static_cast<icUInt32Number>(displayICC.length),
                                icRelativeColorimetric, interpolation);
    if (status == icCmmStatOk)
      status = display.Begin();
    if (status != icCmmStatOk) {
      [report appendFormat:@"FAIL Build display CMM: %s\n", CIccCmm::GetStatusText(status)];
      result.report = report;
      IccDevFinishApplyPreview(result);
      return result;
    }
    if (cmm.GetSourceSamples() != 3 || cmm.GetDestSamples() != 3 ||
        display.GetSourceSamples() != 3 || display.GetDestSamples() != 3) {
      [report appendString:@"FAIL Expected three-channel RGB transforms.\n"];
      result.report = report;
      IccDevFinishApplyPreview(result);
      return result;
    }
    NSString *tables = [NSString stringWithFormat:@"%@ -> %@",
      IccDevPreviewTable(cmm.GetFirstXform()), IccDevPreviewTable(cmm.GetLastXform())];
    NSString *note = @"Both profiles use colorimetric tables.";
    if (intent == icSaturation)
      note = @"No saturation tables. The source uses perceptual and the destination uses colorimetric.";
    else if (intent == icPerceptual)
      note = @"The destination falls back to its colorimetric table.";
    else if (intent == icAbsoluteColorimetric)
      note = @"Colorimetric tables with media white point adjustment.";
    result.intentSummary = [NSString stringWithFormat:@"%@. %@", tables, note];

    const NSUInteger width = edgePixels;
    const NSUInteger height = edgePixels;
    const size_t nPixels = static_cast<size_t>(width) * height;
    std::vector<icFloatNumber> src(nPixels * 3u);
    std::vector<icFloatNumber> matrix(nPixels * 3u);
    std::vector<icFloatNumber> dst(nPixels * 3u);
    std::vector<icUInt8Number> srcRgba(nPixels * 4u);
    std::vector<icUInt8Number> dstRgba(nPixels * 4u);
    std::vector<icUInt8Number> deltaRgba(nPixels * 4u);
    IccDevFillPreviewSource(src, width, height);
    status = cmm.Apply(matrix.data(), src.data(), static_cast<icUInt32Number>(nPixels));
    if (status == icCmmStatOk && !std::all_of(matrix.begin(), matrix.end(),
                                              [](icFloatNumber v) { return std::isfinite(v); })) {
      [report appendString:@"FAIL Non-finite proof RGB output.\n"];
      result.report = report;
      IccDevFinishApplyPreview(result);
      return result;
    }
    if (status == icCmmStatOk)
      status = display.Apply(dst.data(), matrix.data(), static_cast<icUInt32Number>(nPixels));
    if (status != icCmmStatOk) {
      [report appendFormat:@"FAIL\n\nApply RGB preview CMM: %s\n",
        CIccCmm::GetStatusText(status)];
      result.report = report;
      IccDevFinishApplyPreview(result);
      return result;
    }

    if (!std::all_of(dst.begin(), dst.end(),
                     [](icFloatNumber v) { return std::isfinite(v); })) {
      [report appendString:@"FAIL Non-finite RGB output.\n"];
      result.report = report;
      IccDevFinishApplyPreview(result);
      return result;
    }
    double meanDelta = 0.0;
    double maxDelta = 0.0;
    icUInt32Number checksum = 0;
    IccDevEncodeImages(src, dst, srcRgba, dstRgba, deltaRgba,
                       meanDelta, maxDelta, checksum);
    result.sourceImage = IccDevMakeImage(srcRgba, width, height);
    result.appliedImage = IccDevMakeImage(dstRgba, width, height);
    result.deltaImage = IccDevMakeImage(deltaRgba, width, height);
    result.passed =
      result.sourceImage != nil && result.appliedImage != nil &&
      result.deltaImage != nil;

    if (exportPreview && result.passed) {
      NSData *png = UIImagePNGRepresentation(result.appliedImage);
      if (!IccDevVerifyPreviewPNG(png, width, dstRgba) ||
          ![png writeToURL:pngURL options:NSDataWritingAtomic error:&error]) {
        result.passed = NO;
        NSString *detail = error.localizedDescription;
        [report appendFormat:@"FAIL Export PNG: %@\n",
          detail ? detail : @"Could not reproduce applied pixels."];
      }
    }

    NSDictionary *jsonReport = @{
      @"passed": @(result.passed),
      @"edgePixels": @(edgePixels),
      @"profileChain": @"sRGB_v4_ICC_preference.icc -> sRGB_D65_MAT.icc",
      @"renderingIntent": intentName,
      @"renderingIntentCode": @(intent),
      @"profileTables": tables,
      @"intentSummary": result.intentSummary,
      @"displayConversion": @"sRGB_D65_MAT.icc -> Apple sRGB (relative)",
      @"exportedPreview": @(exportPreview && result.passed),
      @"panelColorSpace": @"sRGB",
      @"interpolation": interpName,
      @"meanChannelDelta": @(meanDelta / 255.0),
      @"maxChannelDelta": @(maxDelta / 255.0),
      @"meanChannelDeltaRGB8": @(meanDelta),
      @"maxChannelDeltaRGB8": @(maxDelta),
      @"checksum": [NSString stringWithFormat:@"0x%08x", checksum],
      @"libraryVersion": @ICCPROFLIBVER
    };
    NSString *persistFailure = nil;
    NSData *json = [NSJSONSerialization dataWithJSONObject:jsonReport
                                                   options:NSJSONWritingPrettyPrinted
                                                     error:&error];
    if (!json) {
      persistFailure = [NSString stringWithFormat:@"serialize device results: %@",
        error ? error.localizedDescription : @"serialize failed"];
    } else if (![json writeToURL:reportURL options:NSDataWritingAtomic error:&error]) {
      persistFailure = [NSString stringWithFormat:@"write device results: %@",
        error ? error.localizedDescription : @"write failed"];
    }
    if (persistFailure) {
      if (exportPreview && result.passed)
        [fileManager removeItemAtURL:pngURL error:NULL];
      result.passed = NO;
    }
    [report appendFormat:
      @"%@\n\n"
       "Chain: sRGB_v4_ICC_preference.icc -> sRGB_D65_MAT.icc\n"
       "Intent: %@\n"
       "Tables: %@\n"
       "Display: sRGB_D65_MAT.icc -> Apple sRGB (relative)\n"
       "Interpolation: %@\n"
       "Generated image: %lux%lu RGB ramp and swatch grid\n"
       "sRGB panels: source, applied, per-channel delta amplified 12x\n\n"
       "Mean RGB8 channel delta: %.6f\n"
       "Max RGB8 channel delta:  %.0f\n"
       "Applied RGB8 checksum:   0x%08x\n\n"
       "Report: Documents/apply-preview-report.json\n",
      result.passed ? @"PASS" : @"FAIL", intentName, result.intentSummary, interpName,
      static_cast<unsigned long>(width), static_cast<unsigned long>(height),
      meanDelta, maxDelta, checksum];
    if (persistFailure)
      [report appendFormat:@"FAIL Persist device results: %@\n",
        persistFailure];
    result.report = report;
    IccDevFinishApplyPreview(result);
    return result;
  }
}
