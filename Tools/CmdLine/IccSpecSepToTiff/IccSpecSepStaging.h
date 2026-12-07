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

#ifndef ICCSPECSEPSTAGING_H
#define ICCSPECSEPSTAGING_H

#include <filesystem>
#include <cstddef>
#include <string>
#include <vector>
#include <tiffio.h>

bool icSpecSepCreateStagingDirectory(const std::filesystem::path &output,
                            std::filesystem::path &directory);

// Owns the unpublished directory and the band files created inside it.
class CSpecSepBandDirectory {
public:
  CSpecSepBandDirectory() = default;
  CSpecSepBandDirectory(const CSpecSepBandDirectory &) = delete;
  CSpecSepBandDirectory &operator=(const CSpecSepBandDirectory &) = delete;
  ~CSpecSepBandDirectory();

  bool Create(const char *requested);
  // Optional multi-IFD mode places subsequent bands in ifd_0000-style
  // children of the same unpublished root. EndIfd ends the active child;
  // Windows keeps its directory pinned until publication or cleanup.
  bool BeginIfd(unsigned int zeroBasedIfd);
  void EndIfd();
  // Return an exclusively created TIFF handle; the CTiffImg writer takes
  // ownership of it. POSIX creates relative to the pinned directory; Windows
  // holds the directory against rename and opens the new child exclusively.
  TIFF *OpenBand(unsigned int oneBasedBand, bool bigTiff,
                 std::string &displayPath);
  bool Publish();

private:
  std::filesystem::path m_requested;
  std::filesystem::path m_staging;
  std::filesystem::path m_activeIfd;
  std::vector<std::filesystem::path> m_ifds;
  std::vector<std::filesystem::path> m_bands;
#ifdef _WIN32
  struct ChildIdentity {
    unsigned long volume = 0;
    unsigned long indexHigh = 0;
    unsigned long indexLow = 0;
  };
  void *m_handle = nullptr;
  std::vector<void *> m_ifdHandles;
  std::vector<ChildIdentity> m_ifdIdentities;
  std::vector<std::size_t> m_bandIfdIndices;
#else
  int m_fd = -1;
  int m_activeFd = -1;
#endif
};

#endif
