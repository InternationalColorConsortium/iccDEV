/*
    File:       TiffImg.cpp

    Contains:   Implementation of the CTiffImg class.

    Version:    V1

    Copyright:  (c) see below
*/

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
////////////////////////////////////////////////////////////////////// 
// HISTORY:
//
// -Initial implementation by Max Derhak 5-15-2003
//
//////////////////////////////////////////////////////////////////////

#if !defined(_TIFFIMG_H)
#define _TIFFIMG_H

#include "tiffio.h"                  // need tiff library
#include "IccProfLibConf.h"
#include "icProfileHeader.h"
#include <cstdio>
#include <string>
#include <vector>

#define PHOTO_MINISBLACK  0
#define PHOTO_MINISWHITE  1
#define PHOTO_CIELAB      2
#define PHOTO_ICCLAB      3
#define PHOTO_RGB         4
// PHOTO_PALETTE / PHOTO_UNKNOWN are CTiffImg's INTERNAL photometric values
// (returned by GetPhoto()), and are deliberately NOT libtiff's PHOTOMETRIC_*
// constants.  GetPhoto() must map PHOTOMETRIC_PALETTE to PHOTO_PALETTE so callers
// can detect/reject palette input (#1381), and report anything it does not
// recognise as PHOTO_UNKNOWN instead of silently as PHOTO_MINISWHITE (#1380).
#define PHOTO_PALETTE     5
#define PHOTO_SEPARATED   6  // Explicit colour separations on output.
#define PHOTO_UNKNOWN     0xffffffff

// Declare CTiffImg inside the iccDEV namespace under the library-wide
// USEICCDEVNAMESPACE convention so its definitions in TiffImg.cpp (which wraps
// the whole translation unit in iccDEV for #1428) can enclose this class.  The
// macro is off in the default build, so CTiffImg stays in the global namespace
// there and the three tools that include this header (iccApplyProfiles,
// iccTiffDump, iccSpecSepToTiff) are unaffected; only the Doxygen pass /
// namespace-enabled builds see the wrapper.  The PHOTO_* photometric codes above
// stay as preprocessor macros (no namespace) so callers keep using them as-is.
#ifdef USEICCDEVNAMESPACE
namespace iccDEV {
#endif

// Use the first line of TIFFGetVersion() for compact telemetry and the complete
// runtime notice when a CLI explicitly presents library credits.
std::string icTiffRuntimeVersion();
void icPrintTiffRuntimeNotice(FILE *stream);

// Choose a TIFF photometric for already encoded samples in this data space.
unsigned int icTiffOutputPhoto(icColorSpaceSignature space);

class CTiffImg
{
public:
  CTiffImg();
  virtual ~CTiffImg();

  // Releases the handle and returns the object to its constructed state. For an
  // output it also reports whether the image is complete and flushed: false when
  // fewer than Height() rows (Height() x ImageDepth() lines for a volume) were
  // accepted by WriteLine(), or when libtiff could not flush. libtiff cannot
  // write rows it was never handed, so an early Close() must not read as success.
  bool Close();

  // Match Create()'s requested-destination policy before a caller stages output.
  static bool CanCreateRegularOutput(const char *szFname);

  // nResolutionUnit names the unit fXRes/fYRes are expressed in (one of libtiff's
  // RESUNIT_* codes).  It is a defaulted trailing parameter so the existing callers
  // that do not care keep compiling unchanged and keep writing inch-based output,
  // while the tools that copy a source image's resolution can now carry its unit
  // across as well (#2220).
  // The photometric determines the base component count. Zero nExtraSamples
  // derives the count; a nonzero count must agree with the layout.
  // pPreopenedTiff is an optional, exclusively created TIFF handle for a
  // staged output. Create() takes ownership even when validation fails; the
  // ordinary path-based callers pass the default NULL and keep their policy.
  // pExtraSampleValues optionally names one TIFF ExtraSamples value per extra
  // channel. NULL writes unspecified values. The vector is validated before
  // any output path is opened.
  // nSampleFormat=0 retains the legacy unsigned/IEEE-float depth inference.
  // Explicit sample format and Orientation preserve raw samples without a
  // coordinate or numeric transform. Volumes require tiles and are written
  // with TileDepth=1; line I/O traverses each Z slice in stored Y-row order.
  // Zero nStripRows keeps the automatic strip layout for ordinary callers.
  // Windows batch callers supply the native path for file operations and
  // the corresponding UTF-8 szFname for diagnostics, in Create and Open.
  bool Create(const char *szFname, unsigned int nWidth, unsigned int nHeight,
              unsigned int nBPS, unsigned int nPhoto, unsigned int nSamples, unsigned int nExtraSamples,
              float fXRes, float fYRes, bool bCompress=true, bool bSep=false,
              unsigned int nResolutionUnit=RESUNIT_INCH,
              unsigned int nTileWidth=0, unsigned int nTileHeight=0,
              bool bBigTiff=false, unsigned int nMaxDecodeBufferBytes=0,
              TIFF *pPreopenedTiff=NULL,
              const std::vector<icUInt16Number> *pExtraSampleValues=NULL,
              unsigned int nSampleFormat=0,
              unsigned int nOrientation=ORIENTATION_TOPLEFT,
              unsigned int nImageDepth=1, unsigned int nStripRows=0,
              const wchar_t *widePath=nullptr);
  static bool FitsPackedStripBuffer(unsigned int width, unsigned int height, unsigned int rows);
  // nMaxDecodeBufferBytes bounds one internal strip or tile-band allocation.
  // Zero imposes no policy cap beyond the 32-bit buffer interface. Set
  // ICCDEV_TIFF_MAX_DECODE_MIB or pass a nonzero API argument to impose a
  // smaller containment budget. The API argument takes precedence over the
  // environment. Metadata-only opens allocate neither buffer and are unaffected.
  /** Open one zero-based main-chain IFD. nDirectory does not select SubIFDs.
      Metadata-only mode does not allocate a pixel decode buffer.
      bAllowRawLayout opts into byte-aligned integer/IEEE-float samples,
      orientation metadata, and tiled volume rows in Z,Y order.
      A nonzero nRemainingTileBytes limits retained tile buffers for readers
      sharing a budget. It defers optional depth caching until all are open. */
  bool Open(const char *szFname, bool bMetadataOnly=false, unsigned int nDirectory=0,
            unsigned int nMaxDecodeBufferBytes=0, bool bAllowRawLayout=false,
            unsigned int nRemainingTileBytes=0, const wchar_t *widePath=nullptr);
  // Resolve the command-line default, including its strict environment opt-in.
  static bool GetDefaultDecodeBufferLimit(unsigned int &nBytes);
  bool IsTiled() const { return m_bTiled; }
  // One decoded tile band: the stride a sequential reader or writer advances by.
  unsigned int GetTileBandSize() const { return m_bTiled ? m_nTileBandSize : 0; }
  // Bytes the open tiled image actually holds for decoded tiles. It equals
  // GetTileBandSize() except when a volume read keeps one band per tile row for
  // its depth group, so a budget shared by several open images must charge this
  // figure, not the single-band stride.
  unsigned int GetTileBufferBytes() const { return m_bTiled ? m_nTileBufferBytes : 0; }
  // Before the first read, spend surplus shared bytes on a depth cache.
  // Returns the additional bytes retained, or zero if using the original buffer.
  unsigned int TryCacheDepthTiles(unsigned int availableBytes);
  // Rows per strip that Create() writes for a stripped image of this shape:
  // about 8 KiB per strip, never less than one row and never more than nHeight.
  // nSamplesPerRow is SamplesPerPixel for contiguous planes and 1 for separate
  // planes. Callers use it to size strip-offset tables before creating a file.
  static unsigned int DefaultRowsPerStrip(unsigned int nWidth, unsigned int nBitsPerSample,
                                          unsigned int nSamplesPerRow, unsigned int nHeight);
  bool IsBigTiff() const { return m_hTif && TIFFIsBigTIFF(m_hTif); }
  unsigned int GetTileWidth() const { return m_nTileWidth; }
  unsigned int GetTileHeight() const { return m_nTileHeight; }
  unsigned int GetTileDepth() const { return m_nTileDepth; }
  unsigned int GetDirectory() const { return m_hTif ? TIFFCurrentDirectory(m_hTif) : 0; }
  /** Count at most 4096 main-chain IFDs on an open read handle, excluding
      SubIFDs. Return zero on failure or an overlong chain; restore the selected
      directory before returning when possible. */
  unsigned int GetDirectoryCount();
  TIFF *GetTiffHandle() const { return m_hTif; }
  // True once this object's Create() opened a path or accepted an exclusively
  // created TIFF handle -- i.e. the destination was touched by this run. A caller that
  // discards a failed output needs this to tell "Create() refused the path and
  // touched nothing" from "Create() opened the path and then failed", because
  // only the second case leaves something of ours to remove (#2242).  Reset by
  // Create() and Open(), and deliberately NOT cleared by Close(), so it stays
  // readable on the failure path after Create() has closed the handle.
  bool WasOutputOpened() const { return m_bOutputOpened; }

  bool ReadLine(unsigned char *pBuf);
  bool WriteLine(unsigned char *pBuf);
  
  unsigned int GetWidth() { return m_nWidth;}
  unsigned int GetHeight() { return m_nHeight;}
  unsigned int GetImageDepth() const { return m_nImageDepth; }
  // Physical size in inches, as the names promise.  m_fXRes/m_fYRes are expressed in
  // whatever unit TIFFTAG_RESOLUTIONUNIT names, so the bare division these used to do
  // only yields inches when that unit is RESUNIT_INCH: a centimetre-based image was
  // reported 2.54x too large.  RESUNIT_NONE carries no absolute size at all -- its
  // resolution values fix only an aspect ratio (TIFF 6.0, TIFFTAG_RESOLUTIONUNIT) --
  // so return 0 there and let the caller omit the figure rather than print a
  // meaningless one (#2220).
  double GetWidthIn() { return InchesFromPixels(m_nWidth, m_fXRes); }
  double GetHeightIn() { return InchesFromPixels(m_nHeight, m_fYRes); }
  unsigned int GetBitsPerSample() { return m_nBitsPerSample;}
  // The raw libtiff PHOTOMETRIC_* value read for the open image.  GetPhoto()
  // returns CTiffImg's processing-oriented PHOTO_* classification instead and
  // intentionally folds some TIFF values together.
  icUInt16Number GetTiffPhotometric() const { return m_nPhoto; }
  unsigned int GetPhoto();
  unsigned int GetSamples() { return m_nSamples;}
  // libtiff's ExtraSamples count for the open image, and 0 when tag 338 is absent.
  //
  // This is NOT reliably the count the file stores, and callers must not read it as
  // such.  When the photometric model plus the stored ExtraSamples do not account
  // for SamplesPerPixel, libtiff repairs the directory -- and where tag 338 IS
  // present it overwrites the stored count IN PLACE while leaving the field marked
  // present, so the plain TIFFGetField() in Open() succeeds and hands back the
  // repaired figure.  Measured on libtiff 4.5.1 and 4.7.2 with a 6-sample MinIsBlack
  // file storing ExtraSamples [2]: the IFD carries 1, this answers 5.  libtiff
  // exposes no way to recover the stored count once that has happened -- so Open()
  // reads it out of the IFD directly instead; see GetStoredExtraSamplesCount() below
  // when you need the count the file actually carries.
  //
  // A repaired layout alone cannot identify which samples a source ICC profile
  // describes. A spectral profile can consume all the stored bands.
  unsigned int GetExtraSamples() { return m_nExtraSamples; }
  // Whether libtiff exposes an ExtraSamples declaration for the open image.  It comes
  // from the TIFFGetField() return, which tracks libtiff's field-present bit and is
  // unaffected by the in-place repair above.  That bit is also set by the obsolete
  // Matteing tag (32995), which libtiff folds into ExtraSamples, so this can be true
  // when tag 338 is not in the IFD.  Use GetExtraSamplesTagPresence() to learn what the
  // file physically stores.  GetExtraSamples() answers 0 both for "absent" and for a
  // stored zero-length count, and Open() used to discard the return that separates
  // them (#2386).
  bool HasStoredExtraSamples() const { return m_bExtraSamplesStored; }
  // Physical presence of tag 338 in the selected IFD, read from the IFD bytes rather
  // than from libtiff.  Unknown means the raw scan could not decide (unreadable or
  // malformed directory), which is not the same as absent.  A Matteing-only file is
  // Absent here while HasStoredExtraSamples() is true.
  enum ExtraSamplesTagPresence {
    ExtraSamplesTagUnknown = 0,
    ExtraSamplesTagAbsent,
    ExtraSamplesTagPresent
  };
  ExtraSamplesTagPresence GetExtraSamplesTagPresence() const { return m_extraSamplesTag; }
  // The count libtiff is working with, including when tag 338 is absent and
  // the plain getter returns nothing. This does not say which samples an ICC
  // profile consumes.
  unsigned int GetEffectiveExtraSamples() const { return m_nEffectiveExtraSamples; }
  // Whether the ExtraSamples count the FILE stores could be recovered, and what it is.
  //
  // This is the one thing GetExtraSamples() cannot give you on a repaired file, and it
  // does not come from libtiff at all: Open() reads tag 338's count field straight out
  // of the IFD, because libtiff overwrites the stored count in place and then reports
  // the repaired figure through every getter it has.  On a 6-sample MinIsBlack image
  // storing ExtraSamples [0] this answers 1 while GetExtraSamples() answers 5.
  //
  // True only when tag 338 was found in the selected IFD and its count read.  False
  // means the tag is physically absent or its count could not be read; the two are
  // told apart by GetExtraSamplesTagPresence(), not by HasStoredExtraSamples(), which
  // reflects libtiff's view.  A stored count of 0 is a legitimate value, so the flag
  // is what gates use of the number.
  //
  // Source-profile selection checks this count against libtiff's working count
  // before trusting tag 338. The values below preserve the on-disk types.
  bool HasStoredExtraSamplesCount() const { return m_bStoredExtraSamplesKnown; }
  unsigned int GetStoredExtraSamplesCount() const { return m_nStoredExtraSamplesCount; }
  // Exact tag-338 SHORT values from the selected on-disk IFD, independent of
  // libtiff's effective/repaired values. False includes absent or unreadable
  // payloads; use GetExtraSamplesTagPresence() to distinguish an absent tag.
  bool HasStoredExtraSamplesValues() const { return m_bStoredExtraSamplesValuesKnown; }
  const std::vector<icUInt16Number> &GetStoredExtraSamplesValues() const {
    return m_storedExtraSamplesValues;
  }
  unsigned int GetCompress() { return m_nCompress; }
  unsigned int GetPlanar() { return m_nPlanar; }
  unsigned int GetSampleFormat() { return m_nSampleFormat; }
  unsigned int GetOrientation() { return m_nOrientation; }
  // The unit GetXRes()/GetYRes() are counted in; RESUNIT_INCH when the source image
  // said nothing, which is what libtiff defaults an absent tag to.
  unsigned int GetResolutionUnit() { return m_nResolutionUnit; }
  float GetXRes() {return m_fXRes;}
  float GetYRes() {return m_fYRes;}

  unsigned int GetBytesPerLine() { return m_nBytesPerLine; }

  bool GetIccProfile(unsigned char *&pProfile, unsigned int  &nLen);
  bool SetIccProfile(unsigned char *pProfile, unsigned int  nLen);

protected:
  bool CalcTileLayout(unsigned int nMaxTileBandBytes=0);
  bool SetupTiles(unsigned int nMaxTileBandBytes=0, unsigned int nRemainingTileBytes=0);
  unsigned int DepthTileCacheBytes() const;
  bool ReadTileLine(unsigned char *pBuf);
  bool WriteTileLine(const unsigned char *pBuf);
  // Shared by GetWidthIn()/GetHeightIn(); see the comment on those.  Guards fRes as
  // well as the unit because it is genuinely observable as zero: a freshly constructed
  // object has it, and so does one whose Open() failed, since the failure path runs
  // Close() and Close() resets it before the non-positive-resolution fix-up is reached.
  // Both members are zero together in those states, so the old bare division computed
  // 0.0/0.0 and returned a NaN.
  double InchesFromPixels(unsigned int nPixels, float fRes)
  {
    if (fRes <= 0.0f ||
        (m_nResolutionUnit != RESUNIT_INCH &&
         m_nResolutionUnit != RESUNIT_CENTIMETER))
      return 0.0;

    double dInches = (double)nPixels / (double)fRes;
    if (m_nResolutionUnit == RESUNIT_CENTIMETER)
      dInches /= 2.54;

    return dInches;
  }

  TIFF *m_hTif;
  bool m_bTiled = false;
  bool m_bMetadataOnly = false;
  bool m_bAllowRawLayout = false;
  unsigned int m_nTileWidth = 0;
  unsigned int m_nTileHeight = 0;
  unsigned int m_nTileDepth = 1;
  unsigned int m_nTileSize = 0;
  unsigned int m_nTileRowSize = 0;
  unsigned int m_nTilesAcross = 0;
  unsigned int m_nTileBandSize = 0;
  unsigned int m_nTileBufferLimit = 0;
  unsigned int m_nTileBufferBytes = 0;
  bool m_bDepthTileCache = false;
  bool m_bRead;
  bool m_bOutputOpened;

  unsigned int m_nWidth;
  unsigned int m_nHeight;
  unsigned int m_nImageDepth;
  icUInt16Number m_nBitsPerSample;
  icUInt16Number m_nBytesPerSample;
  icUInt16Number m_nPhoto;
  icUInt16Number m_nSamples;
  icUInt16Number m_nExtraSamples;
  bool m_bExtraSamplesStored;
  ExtraSamplesTagPresence m_extraSamplesTag = ExtraSamplesTagUnknown;
  icUInt16Number m_nEffectiveExtraSamples;
  icUInt16Number m_nStoredExtraSamplesCount;
  bool m_bStoredExtraSamplesKnown;
  std::vector<icUInt16Number> m_storedExtraSamplesValues;
  bool m_bStoredExtraSamplesValuesKnown;
  icUInt16Number m_nPlanar;
  icUInt16Number m_nCompress;
  icUInt16Number m_nSampleFormat;
  icUInt16Number m_nOrientation;
  icUInt16Number m_nResolutionUnit;

  float m_fXRes;
  float m_fYRes;

  unsigned int m_nBytesPerLine;
  unsigned int m_nRowsPerStrip;
  unsigned int m_nStripSize;
  unsigned int m_nStripSamples;
  unsigned int m_nStripsPerSample;
  unsigned int m_nBytesPerStripLine;

  unsigned char *m_pStripBuf;

  unsigned int m_nCurLine;
  unsigned int m_nCurDepth;
  unsigned int m_nCurStrip;

  unsigned char *m_pProfile;
  unsigned int m_nProfileLength;
};

#ifdef USEICCDEVNAMESPACE
} //namespace iccDEV
#endif

#endif // !defined(_TIFFIMG_H)
