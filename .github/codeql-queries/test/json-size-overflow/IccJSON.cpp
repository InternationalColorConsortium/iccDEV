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
// Model the inline ABI namespace and the project's JSON type alias.
namespace nlohmann {
inline namespace json_abi_test {
template<class T> struct basic_json {
  unsigned long long size() const;
};
}
}
using IccJson = nlohmann::basic_json<int>;
typedef unsigned int icUInt32Number;

// The IccJSON filename keeps these controls inside the rule's path filter.
icUInt32Number coordinateCount(const IccJson &coords)
{
  return (icUInt32Number)coords.size();
}

bool hasEntries(const IccJson &data)
{
  return (bool)data.size();
}

// The standalone query extractor has no standard library headers.
struct ChannelLabel {
  unsigned long long size() const;
};
ChannelLabel icChannelLabel();

int headingWidth()
{
  return 3 + (int)icChannelLabel().size();
}

struct TokenList {
  unsigned long long size() const;
};

int tokenCount(const TokenList &line)
{
  return (int)line.size();
}
