/** @file
File:       IccJsonImport.h

Contains:   Internal file import helpers shared by the IccJSON readers

Version:    V1

Copyright:  (c) see Software License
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
#ifndef ICC_JSON_IMPORT_H
#define ICC_JSON_IMPORT_H

#include "IccIoJson.h"

#ifdef USEICCDEVNAMESPACE
namespace iccDEV {
#endif

namespace IccJsonImport {

// Calculators check the name before looking for an ancestor or opening a file.
bool CheckName(const std::string &filename, const char *what, std::string &parseStr);

// Call only after CheckName succeeds. Return the length checked at open time.
CIccIO *OpenValidated(const std::string &filename, const char *what,
                      std::string &parseStr, size_t &fileLen);

// Check the import policy, open the file and validate its reported length.
// On success the caller owns the stream and fileLen holds the checked length,
// which can be zero for a host stream. On failure append a diagnostic to
// parseStr and return nullptr without setting fileLen.
inline CIccIO *Open(const std::string &filename, const char *what,
                    std::string &parseStr, size_t &fileLen)
{
  if (!CheckName(filename, what, parseStr))
    return nullptr;
  return OpenValidated(filename, what, parseStr, fileLen);
}

} // namespace IccJsonImport

#ifdef USEICCDEVNAMESPACE
} // namespace iccDEV
#endif

#endif // ICC_JSON_IMPORT_H
