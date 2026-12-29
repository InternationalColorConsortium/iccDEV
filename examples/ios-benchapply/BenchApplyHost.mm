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
#import "BenchApplyHost.h"
#include "BenchTimer.h"
#include "IccCmm.h"
#include "IccCmmThread.h"
#include "IccProfLibVer.h"
#include "IccProfile.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <memory>
#include <vector>

// Keep allocation, deterministic input generation and hashing outside the
// timer. The RGB round trip and the DeviceLink have different output widths.
static NSDictionary *IccDevMeasure(CIccCmm &cmm, icUInt32Number nPixels,
                                   int nRepeats, icUInt32Number seed,
                                   NSString *expected, NSMutableString *summary,
                                   int nThreads = 1)
{
  const icUInt16Number nSrc = cmm.GetSourceSamples();
  const icUInt16Number nDst = cmm.GetDestSamples();
  if (!nSrc || !nDst || nPixels <= kBenchPathologicalRows || nRepeats < 1) {
    [summary appendString:@"FAIL: Expected valid channel counts and a nonempty workload.\n"];
    return nil;
  }
  std::vector<icFloatNumber> src((size_t)nPixels * nSrc);
  std::vector<icFloatNumber> dst((size_t)nPixels * nDst);
  icBenchFill(src.data(), nPixels, nSrc, seed);

  // icBenchRun performs the same single warm-up as the desktop CLI.
  icStatusCMM status = icCmmStatOk;
  const BenchStats stats = icBenchRun(
    [&]() {
      if (status == icCmmStatOk)
        status = cmm.Apply(dst.data(), src.data(), nPixels);
    },
    nPixels, nRepeats);
  if (status != icCmmStatOk) {
    [summary appendFormat:@"FAIL: Apply: %s\n", CIccCmm::GetStatusText(status)];
    return nil;
  }

  // Verify the timed batch against one-pixel calls with this build's
  // floating-point settings. Source and destination widths can differ for CLUTs.
  // The final input rows deliberately include NaN/Inf.
  std::vector<icFloatNumber> reference(nDst);
  for (icUInt32Number i = 0; i < nPixels; ++i) {
    const size_t srcOffset = static_cast<size_t>(i) * nSrc;
    const size_t dstOffset = static_cast<size_t>(i) * nDst;
    const icStatusCMM checkStatus = cmm.Apply(reference.data(), src.data() + srcOffset);
    if (checkStatus != icCmmStatOk ||
        std::memcmp(reference.data(), dst.data() + dstOffset,
                    static_cast<size_t>(nDst) * sizeof(icFloatNumber)) != 0) {
      [summary appendFormat:@"FAIL: Single-pixel check failed at pixel %u.\n", i];
      return nil;
    }
    if (i < nPixels - kBenchPathologicalRows) {
      for (auto value : reference) {
        if (!std::isfinite(value)) {
          [summary appendFormat:@"FAIL: Non-finite output at pixel %u.\n", i];
          return nil;
        }
      }
    }
  }

  NSString *checksum = [NSString stringWithFormat:@"0x%08x",
    icBenchChecksum(dst.data(), dst.size())];
  const bool passed = !expected || [checksum isEqualToString:expected];
  [summary appendFormat:
    @"Threads: %d\nPixels: %u\nInput seed: %u\nRepeats: %d\n"
     "Median: %.3f Mpx/s\nMin:    %.3f Mpx/s\nMax:    %.3f Mpx/s\n"
     "Hash:   %@\n",
    nThreads, nPixels, seed, nRepeats, stats.medianMpxPerSec, stats.minMpxPerSec,
    stats.maxMpxPerSec, checksum];
  [summary appendString:@"All batch values match single-pixel output.\n"];
  if (!passed)
    [summary appendFormat:@"FAIL: expected %@\n", expected];

  return @{
    @"passed": @(passed),
    @"singlePixelMatch": @YES,
    @"comparedSamples": @(dst.size()),
    @"seed": @(seed),
    @"threads": @(nThreads),
    @"pixels": @(nPixels),
    @"repeats": @(nRepeats),
    @"medianMpxPerSec": @(stats.medianMpxPerSec),
    @"minMpxPerSec": @(stats.minMpxPerSec),
    @"maxMpxPerSec": @(stats.maxMpxPerSec),
    @"checksum": checksum
  };
}

#ifdef ICCDEV_BENCHAPPLY_CLUT_NAME
static bool IccDevMeasureClut(NSMutableString *summary, int nRepeats,
                              NSMutableDictionary *report)
{
  NSString *path = [[NSBundle mainBundle] pathForResource:@ICCDEV_BENCHAPPLY_CLUT_NAME
                                                   ofType:nil];
  if (!path) {
    [summary appendString:@"FAIL: Bundled CLUT fixture not found\n"];
    return false;
  }

  CIccCmm cmm(icSigUnknownData, icSigUnknownData, true);
  icStatusCMM status = cmm.AddXform(path.fileSystemRepresentation, icPerceptual,
                                     icInterpLinear);
  if (status == icCmmStatOk)
    status = cmm.Begin();
  if (status != icCmmStatOk) {
    [summary appendFormat:@"FAIL: Build CLUT CMM: %s\n", CIccCmm::GetStatusText(status)];
    return false;
  }
  if (cmm.GetSourceSamples() != 3 || cmm.GetDestSamples() != 8) {
    [summary appendString:@"FAIL: Expected a 3-to-8 channel DeviceLink\n"];
    return false;
  }

  [summary appendString:@"\nCLUT: RGB -> 8CLR, trilinear\nIntent: perceptual\n"];
  // Match the desktop thread sweep. Each row must independently match the
  // same reference, even when both implementations agree with each other.
  auto measure = [&](CIccCmm &chain, int threads) {
    return IccDevMeasure(chain, 1048576, nRepeats, 20260820u, @"0xa6eced7f",
                         summary, threads);
  };
  report[@"clut"] = measure(cmm, 1);
  if (!report[@"clut"])
    return false;

  std::unique_ptr<CIccThreadedCmm> threaded(CIccThreadedCmm::Attach(&cmm, 4, false));
  if (!threaded) {
    [summary appendString:@"FAIL: Attach threaded CLUT CMM\n"];
    return false;
  }
  [summary appendString:@"\nCLUT: threaded RGB -> 8CLR\n"];
  report[@"clutThreaded"] = measure(*threaded, threaded->GetNumThreads());
  return report[@"clutThreaded"] != nil;
}
#endif

static NSString *IccDevFinishBenchApply(NSMutableString *summary,
                                        bool bPassed,
                                        int nChecks)
{
  std::printf("ICCDEV_BENCHAPPLY_TESTS %s (%d checks)\n",
              bPassed ? "PASS" : "FAIL", nChecks);
  std::fflush(stdout);
  if ([[NSProcessInfo processInfo].arguments containsObject:@"--exit-after-tests"])
    std::exit(bPassed ? 0 : 1);
  return summary;
}

NSString *IccDevRunBenchApply(icUInt32Number nPixels, int nRepeats)
{
  @autoreleasepool {
    NSOperatingSystemVersion os = [NSProcessInfo processInfo].operatingSystemVersion;
    NSDateFormatter *formatter = [[NSDateFormatter alloc] init];
    formatter.dateStyle = NSDateFormatterMediumStyle;
    formatter.timeStyle = NSDateFormatterMediumStyle;
    NSString *runDate = [formatter stringFromDate:[NSDate date]];
    NSDictionary *info = [[NSBundle mainBundle] infoDictionary];
    NSString *shortVersion = info[@"CFBundleShortVersionString"];
    NSString *buildVersion = info[@"CFBundleVersion"];
    NSMutableString *summary = [NSMutableString stringWithFormat:
      @"ICCDEV BENCHMARK\n"
       "iccBenchApply Mobile POC\n"
       "========================\n\n"
       "Run: %@\n"
       "App: %@ (%@)\n"
       "ICC: https://www.color.org/\n"
       "Repo: https://github.com/InternationalColorConsortium/iccDEV\n"
       "Library: IccProfLib %s\n"
       "Platform: iOS %ld.%ld.%ld\n"
       "Apple NEON: %s\n\n",
      runDate, shortVersion ? shortVersion : @"unknown",
      buildVersion ? buildVersion : @"unknown", ICCPROFLIBVER,
      static_cast<long>(os.majorVersion), static_cast<long>(os.minorVersion),
      static_cast<long>(os.patchVersion), ICCDEV_BENCHAPPLY_NEON];

    NSFileManager *fileManager = [NSFileManager defaultManager];
    NSURL *documents = [[fileManager
      URLsForDirectory:NSDocumentDirectory inDomains:NSUserDomainMask] firstObject];
    NSURL *reportURL = documents
      ? [documents URLByAppendingPathComponent:@"bench-results.json"] : nil;
    if (!reportURL) {
      [summary appendString:@"FAIL\n\nResolve Documents/bench-results.json\n"];
      return IccDevFinishBenchApply(summary, false, 0);
    }
    NSError *error = nil;
    if ([fileManager fileExistsAtPath:reportURL.path] &&
        ![fileManager removeItemAtURL:reportURL error:&error]) {
      [summary appendFormat:@"FAIL\n\nRemove stale device results: %s\n",
        error ? error.localizedDescription.UTF8String : "remove failed"];
      return IccDevFinishBenchApply(summary, false, 0);
    }

    NSString *path = [[NSBundle mainBundle] pathForResource:@"sRGB_D65_MAT" ofType:@"icc"];
    if (!path) {
      [summary appendString:@"FAIL\n\nBundled RGB fixture not found\n"];
      return IccDevFinishBenchApply(summary, false, 0);
    }

    CIccCmm cmm(icSigRgbData, icSigRgbData, true);
    const icStatusCMM addStat1 =
      cmm.AddXform(path.fileSystemRepresentation, icRelativeColorimetric,
                   icInterpLinear);
    const icStatusCMM addStat2 =
      cmm.AddXform(path.fileSystemRepresentation, icRelativeColorimetric,
                   icInterpLinear);
    icStatusCMM buildStat = addStat1;
    if (buildStat == icCmmStatOk)
      buildStat = addStat2;
    if (buildStat == icCmmStatOk)
      buildStat = cmm.Begin();
    if (buildStat != icCmmStatOk) {
      [summary appendFormat:@"FAIL\n\nBuild RGB round-trip CMM: %s\n",
        CIccCmm::GetStatusText(buildStat)];
      return IccDevFinishBenchApply(summary, false, 0);
    }

    if (cmm.GetSourceSamples() != 3 || cmm.GetDestSamples() != 3) {
      [summary appendString:@"FAIL\n\nExpected an RGB round trip.\n"];
      return IccDevFinishBenchApply(summary, false, 0);
    }

    [summary appendString:
      @"Chain: sRGB_D65_MAT.icc -> sRGB_D65_MAT.icc\n"
       "Intent: relative colorimetric\n"
       "Profile path: matrix/curve\n"];
    // Only the Standard matrix workload uses the reference pixel count.
    NSString *expected = nPixels == 65536 ? @"0x97803a50" : nil;
    NSMutableDictionary *report = [IccDevMeasure(cmm, nPixels, nRepeats, 20260907u,
                                                 expected, summary) mutableCopy];
    if (!report)
      return IccDevFinishBenchApply(summary, false, 0);
    report[@"profilePath"] = @"matrix/curve";
    report[@"libraryVersion"] = @ICCPROFLIBVER;
    report[@"appleNeon"] = @ICCDEV_BENCHAPPLY_NEON;
    bool passed = [report[@"passed"] boolValue];
    int checks = 1;
#ifdef ICCDEV_BENCHAPPLY_CLUT_NAME
    if (!IccDevMeasureClut(summary, nRepeats, report))
      return IccDevFinishBenchApply(summary, false, checks);
    passed = passed && [report[@"clut"][@"passed"] boolValue] &&
      [report[@"clutThreaded"][@"passed"] boolValue];
    checks += 2;
#else
    [summary appendString:@"\nSKIP: No CLUT profile configured\n"];
    report[@"clut"] = @{@"skipped": @YES};
#endif
    report[@"passed"] = @(passed);
    NSData *json = [NSJSONSerialization dataWithJSONObject:report
                      options:NSJSONWritingPrettyPrinted error:&error];
    bool written = json &&
      [json writeToURL:reportURL options:NSDataWritingAtomic error:&error];
    if (!written) {
      [summary appendFormat:@"Persist device results: %s\n",
        error ? error.localizedDescription.UTF8String : "no output location"];
      passed = false;
    }
    else {
      [summary appendString:@"\nReport: Documents/bench-results.json\n"];
    }

    [summary appendString:passed ? @"PASS\n" : @"FAIL\n"];
    return IccDevFinishBenchApply(summary, passed, checks);
  }
}
