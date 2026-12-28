/** @file
 *  File:       IccIsapiHttp.cpp
 *
 *  Contains:   HTTP response helpers with security headers for IIS ISAPI.
 *
 *  Version:    V1
 *
 *  Copyright:  (c) see ICC Software License
 *
 *  See IccIsapiHttp.h for design rationale and header list.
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
#include "IccIsapiHttp.h"
#include "IccIsapiSanitize.h"

#ifdef max
#undef max
#endif
#ifdef min
#undef min
#endif

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace iccIsapi {

bool SendResponse(LPEXTENSION_CONTROL_BLOCK ecb,
                  LPCSTR status,
                  LPCSTR contentType,
                  const std::string& body,
                  LPCSTR extraHeaders)
{
  if (!ecb || !ecb->ServerSupportFunction || !ecb->WriteClient) {
    return false;
  }

  std::string headers("Content-Type: ");
  headers += contentType;
  headers += "\r\nContent-Length: ";
  headers += std::to_string(body.size());
  headers += "\r\n";
  if (extraHeaders) {
    headers += extraHeaders;
  }
  headers += "\r\n";

  HSE_SEND_HEADER_EX_INFO headerInfo{};
  headerInfo.pszStatus = const_cast<LPSTR>(status);
  headerInfo.cchStatus = static_cast<DWORD>(std::strlen(status));
  headerInfo.pszHeader = const_cast<LPSTR>(headers.c_str());
  headerInfo.cchHeader = static_cast<DWORD>(headers.size());
  headerInfo.fKeepConn = FALSE;

  if (!ecb->ServerSupportFunction(ecb->ConnID,
                                  HSE_REQ_SEND_RESPONSE_HEADER_EX,
                                  &headerInfo,
                                  nullptr,
                                  nullptr)) {
    return false;
  }

  DWORD bytes = static_cast<DWORD>(body.size());
  return ecb->WriteClient(ecb->ConnID,
                          const_cast<char*>(body.data()),
                          &bytes,
                          0) != FALSE;
}

bool Send405(LPEXTENSION_CONTROL_BLOCK ecb,
             LPCSTR allowedMethod,
             const std::string& message)
{
  return SendResponse(ecb,
                      "405 Method Not Allowed",
                      "application/json; charset=utf-8",
                      std::string("{\"error\":\"") + JsonEscape(message) + "\"}");
}

bool Send400(LPEXTENSION_CONTROL_BLOCK ecb,
             const std::string& rawMessage)
{
  const std::string safe = SanitizeErrorMessage(rawMessage);
  return SendResponse(ecb,
                      "400 Bad Request",
                      "application/json; charset=utf-8",
                      std::string("{\"error\":\"") + JsonEscape(safe) + "\"}");
}

bool Send403(LPEXTENSION_CONTROL_BLOCK ecb,
             const std::string& rawMessage)
{
  const std::string safe = SanitizeErrorMessage(rawMessage);
  return SendResponse(ecb,
                      "403 Forbidden",
                      "application/json; charset=utf-8",
                      std::string("{\"error\":\"") + JsonEscape(safe) + "\"}");
}

bool Send415(LPEXTENSION_CONTROL_BLOCK ecb,
             const std::string& rawMessage)
{
  const std::string safe = SanitizeErrorMessage(rawMessage);
  return SendResponse(ecb,
                      "415 Unsupported Media Type",
                      "application/json; charset=utf-8",
                      std::string("{\"error\":\"") + JsonEscape(safe) + "\"}");
}

bool Send429(LPEXTENSION_CONTROL_BLOCK ecb,
             const std::string& rawMessage)
{
  const std::string safe = SanitizeErrorMessage(rawMessage);
  return SendResponse(ecb,
                      "429 Too Many Requests",
                      "application/json; charset=utf-8",
                      std::string("{\"error\":\"") + JsonEscape(safe) + "\"}");
}

bool Send500(LPEXTENSION_CONTROL_BLOCK ecb)
{
  return SendResponse(ecb,
                      "500 Internal Server Error",
                      "application/json; charset=utf-8",
                      std::string("{\"error\":\"Internal server error.\"}"));
}

std::string GetLastErrorString(DWORD error)
{
  LPSTR message = nullptr;
  const DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER |
                      FORMAT_MESSAGE_FROM_SYSTEM |
                      FORMAT_MESSAGE_IGNORE_INSERTS;
  const DWORD length = FormatMessageA(flags,
                                      nullptr,
                                      error,
                                      MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
                                      reinterpret_cast<LPSTR>(&message),
                                      0,
                                      nullptr);
  std::string text;
  if (length && message) {
    text.assign(message, length);
  }
  else {
    text = "Win32 error ";
    text += std::to_string(error);
  }

  if (message) {
    LocalFree(message);
  }

  while (!text.empty() && (text.back() == '\r' || text.back() == '\n')) {
    text.pop_back();
  }

  return text;
}

std::vector<unsigned char> ReadRequestBody(LPEXTENSION_CONTROL_BLOCK ecb,
                                           size_t maxBytes)
{
  if (!ecb) {
    return {};
  }

  const DWORD totalBytes = std::max(ecb->cbTotalBytes, ecb->cbAvailable);

  // Reject oversized uploads BEFORE allocation - CWE-789 prevention.
  if (static_cast<size_t>(totalBytes) > maxBytes) {
    return {};
  }

  std::vector<unsigned char> body(totalBytes);
  DWORD copied = 0;

  if (totalBytes == 0) {
    return body;
  }

  if (ecb->cbAvailable && ecb->lpbData) {
    copied = std::min(ecb->cbAvailable, totalBytes);
    std::memcpy(body.data(), ecb->lpbData, copied);
  }

  while (copied < totalBytes) {
    DWORD chunk = totalBytes - copied;
    if (!ecb->ReadClient ||
        !ecb->ReadClient(ecb->ConnID, body.data() + copied, &chunk) ||
        chunk == 0) {
      body.resize(copied);
      return body;
    }
    copied += chunk;
  }

  return body;
}

std::string GetServerVariableString(LPEXTENSION_CONTROL_BLOCK ecb,
                                    const char* name)
{
  if (!ecb || !ecb->GetServerVariable || !name) {
    return std::string();
  }

  DWORD size = 0;
  if (ecb->GetServerVariable(ecb->ConnID, const_cast<char*>(name), nullptr, &size) ||
      GetLastError() != ERROR_INSUFFICIENT_BUFFER ||
      size == 0) {
    return std::string();
  }

  std::vector<char> value(size);
  if (!ecb->GetServerVariable(ecb->ConnID,
                              const_cast<char*>(name),
                              value.data(),
                              &size)) {
    return std::string();
  }

  return std::string(value.data());
}

}  // namespace iccIsapi
