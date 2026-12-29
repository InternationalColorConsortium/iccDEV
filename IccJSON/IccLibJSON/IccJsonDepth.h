/** @file
File:       IccJsonDepth.h

Contains:   Nesting limit for JSON documents, shared by IccJSON and IccConnect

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
#ifndef _ICCJSONDEPTH_H
#define _ICCJSONDEPTH_H

#include <cstddef>
#include <string>

// Header-only on purpose. IccConnect and IccJSON define helpers with the same
// names, so a static link of IccConnect must not need an IccJSON object.

// Deepest nesting of objects and arrays a JSON document may have. nlohmann
// parses and destroys a document of any depth, but copying or comparing a
// parsed value recurses once per level, so a document nested 100,000 deep
// overflowed the stack in the first copy the reader made (#3209). libxml2's
// own cap on XML depth, which the XML reader relies on, is also 256. The
// tracked JSON documents nest at most 13 levels deep, and 32 nested
// calculators, the calculator limit, reach 70.
const int kIccJsonMaxDepth = 256;

// Counts the brackets of the first JSON value, skipping string contents, and
// stops once that value closes or the count passes kIccJsonMaxDepth. This is
// not a JSON parser: on a valid document the count is exactly the nesting
// depth, and on anything else the caller's parse reports the error. A full
// nlohmann pass, through its SAX interface, made iccFromJson about 55% slower
// on a 22 MB document, because the lexer converts every number and copies
// every string; this reads each byte once and keeps nothing.
class CIccJsonDepthScan
{
public:
  // Scans the next n bytes. Returns false once the verdict is known.
  bool Scan(const char *p, size_t n)
  {
    for (size_t i = 0; i < n; i++) {
      const char c = p[i];
      if (m_bInString) {
        if (m_bEscape)
          m_bEscape = false;
        else if (c == '\\')
          m_bEscape = true;
        else if (c == '"')
          m_bInString = false;
      }
      else if (c == '"') {
        m_bInString = true;
      }
      else if (c == '[' || c == '{') {
        if (++m_nDepth > kIccJsonMaxDepth) {
          m_bTooDeep = true;
          return false;
        }
      }
      else if (c == ']' || c == '}') {
        // The first value has closed. Stopping here leaves any text after
        // it, which "stream >> json" ignores, out of the count.
        if (--m_nDepth <= 0)
          return false;
      }
    }
    return true;
  }

  bool TooDeep() const { return m_bTooDeep; }

private:
  int  m_nDepth = 0;
  bool m_bInString = false;
  bool m_bEscape = false;
  bool m_bTooDeep = false;
};

// False when the JSON value at the start of the text nests more than
// kIccJsonMaxDepth objects and arrays deep. No tree is built. Text after the
// value is not counted, and text that is not JSON is left to the caller's own
// parse to report.
inline bool icJsonDepthWithinLimit(const std::string &text)
{
  CIccJsonDepthScan scan;
  scan.Scan(text.data(), text.size());
  return !scan.TooDeep();
}

#endif // _ICCJSONDEPTH_H
