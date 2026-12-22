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

#include "IccSpecSepStaging.h"
#include "IccFileUtil.h"

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <system_error>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

static HANDLE openPinnedIfdDirectory(const std::filesystem::path &path,
                                     BY_HANDLE_FILE_INFORMATION &info)
{
  HANDLE handle = CreateFileW(path.c_str(), DELETE | FILE_READ_ATTRIBUTES,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_EXISTING,
                              FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT,
                              nullptr);
  if (handle == INVALID_HANDLE_VALUE)
    return nullptr;
  if (!GetFileInformationByHandle(handle, &info) ||
      !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
      (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
    CloseHandle(handle);
    return nullptr;
  }
  return handle;
}

// TIFFClientOpen owns the already-exclusive Win32 file handle on success.
// Keeping all I/O on that handle avoids a second path lookup by TIFFOpen.
static tmsize_t winTiffRead(thandle_t handle, void *buffer, tmsize_t size)
{
  if (size < 0 || static_cast<uint64_t>(size) > MAXDWORD)
    return -1;
  DWORD read = 0;
  return ReadFile(static_cast<HANDLE>(handle), buffer, static_cast<DWORD>(size),
                  &read, nullptr) ? static_cast<tmsize_t>(read) : -1;
}

static tmsize_t winTiffWrite(thandle_t handle, void *buffer, tmsize_t size)
{
  if (size < 0 || static_cast<uint64_t>(size) > MAXDWORD)
    return -1;
  DWORD written = 0;
  return WriteFile(static_cast<HANDLE>(handle), buffer, static_cast<DWORD>(size),
                   &written, nullptr) ? static_cast<tmsize_t>(written) : -1;
}

static toff_t winTiffSeek(thandle_t handle, toff_t offset, int origin)
{
  DWORD method;
  switch (origin) {
  case SEEK_SET: method = FILE_BEGIN; break;
  case SEEK_CUR: method = FILE_CURRENT; break;
  case SEEK_END: method = FILE_END; break;
  default: return static_cast<toff_t>(-1);
  }
  LARGE_INTEGER move, position;
  move.QuadPart = static_cast<LONGLONG>(offset);
  return SetFilePointerEx(static_cast<HANDLE>(handle), move, &position, method)
           ? static_cast<toff_t>(position.QuadPart) : static_cast<toff_t>(-1);
}

static int winTiffClose(thandle_t handle)
{
  return CloseHandle(static_cast<HANDLE>(handle)) ? 0 : -1;
}

static toff_t winTiffSize(thandle_t handle)
{
  LARGE_INTEGER size;
  return GetFileSizeEx(static_cast<HANDLE>(handle), &size) && size.QuadPart >= 0
           ? static_cast<toff_t>(size.QuadPart) : 0;
}

static int winTiffMap(thandle_t, void **, toff_t *) { return 0; }
static void winTiffUnmap(thandle_t, void *, toff_t) {}
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#if defined(__linux__)
#include <sys/syscall.h>
#include <linux/fs.h>
#elif defined(__EMSCRIPTEN__) && !defined(__wasm_atomics__)
#include <emscripten/emscripten.h>

// The packaged module owns its single-threaded MEMFS. No other caller can
// create the destination between lookup and rename in this synchronous call.
// Mounted filesystems and filesystem callbacks do not have that guarantee.
EM_JS_DEPS(specSepPublish, "$FS,$UTF8ToString");
EM_JS(int, icSpecSepPublishMemfs, (const char *from, const char *to, int exists, int unsupported, int ioError), {
  try {
    if (!FS.root || !FS.filesystems || !FS.filesystems.MEMFS || FS.trackingDelegate)
      return unsupported;
    const src = UTF8ToString(from);
    const dst = UTF8ToString(to);
    const parent = FS.lookupPath(src, {parent: true}).node;
    if (!parent.mount || parent.mount !== FS.root.mount ||
        parent.mount.type !== FS.filesystems.MEMFS ||
        parent !== FS.lookupPath(dst, {parent: true}).node)
      return unsupported;
    if (FS.lookupPath(dst, {follow: false, follow_mount: false, noent_okay: true}).node)
      return exists;
    FS.rename(src, dst);
    return 0;
  } catch (e) {
    return e.errno || ioError;
  }
});
#endif
#endif

//===================================================

// Write inside a new sibling directory so TIFFOpen(..., "w") cannot truncate a
// previous result.  Creating the directory is exclusive; its child name is
// unique to this run, and the final rename stays on the destination volume.
bool icSpecSepCreateStagingDirectory(const std::filesystem::path &output, std::filesystem::path &directory)
{
  const std::filesystem::path parent = output.has_parent_path() ? output.parent_path() : ".";
#if defined(_WIN32)
  // create_directory is exclusive; use an unpredictable name and pin its
  // handle through publication. OpenBand creates each child exclusively.
  std::random_device random;
  const uint64_t nonce = (static_cast<uint64_t>(random()) << 32) | random();
  for (unsigned int attempt = 0; attempt < 100; ++attempt) {
    const auto candidate = parent / (".iccdev-specsep-" + std::to_string(nonce) +
                                     "-" + std::to_string(attempt));
    std::error_code error;
    if (std::filesystem::create_directory(candidate, error)) {
      directory = candidate;
      return true;
    }
    if (error && error != std::errc::file_exists)
      return false;
  }
  return false;
#else
  // mkdtemp atomically creates the sibling directory with mode 0700.
  const std::string pattern = (parent / ".iccdev-specsep-XXXXXX").string();
  std::vector<char> name(pattern.begin(), pattern.end());
  name.push_back('\0');
  if (!mkdtemp(name.data()))
    return false;
  directory = name.data();
  return true;
#endif
}

#if !defined(_WIN32)
static bool isStagingDirectory(int fd, const std::filesystem::path &path)
{
  struct stat opened, named;
  return fd >= 0 && fstat(fd, &opened) == 0 && lstat(path.c_str(), &named) == 0 &&
         opened.st_dev == named.st_dev && opened.st_ino == named.st_ino;
}

// Bands are written under a private 0700 directory. Publish it as a plain
// mkdir(0775) would appear: the caller's umask and inherited setgid apply,
// but never world write, matching the band files. A private probe reports
// that mode without changing the process umask.
static bool applyPublishedMode(int fd)
{
  static const char probe[] = ".iccdev-mode";
  if (mkdirat(fd, probe, 0775) != 0)
    return false;
  struct stat info;
  const bool probed = fstatat(fd, probe, &info, AT_SYMLINK_NOFOLLOW) == 0;
  const bool removed = unlinkat(fd, probe, AT_REMOVEDIR) == 0;
  return probed && removed && fchmod(fd, info.st_mode & (S_ISGID | 0775)) == 0;
}
#endif

bool CSpecSepBandDirectory::Create(const char *requested)
{
  m_requested = requested;
  // Treat "bands/" as "bands", preserving the meaning of intermediate symlinks.
  while (!m_requested.empty() && !m_requested.has_filename() &&
         m_requested != m_requested.root_path())
    m_requested = m_requested.parent_path();
  const auto leaf = m_requested.filename();
  if (leaf.empty() || leaf == "." || leaf == "..") {
    fprintf(stderr, "Expected the name of a new band output directory.\n");
    return false;
  }

  std::error_code error;
  const auto status = std::filesystem::symlink_status(m_requested, error);
  if (error && error != std::errc::no_such_file_or_directory) {
    fprintf(stderr, "Cannot inspect band output path %s: %s\n",
            icSanitizeConsoleText(requested).c_str(),
            icSanitizeConsoleText(error.message()).c_str());
    return false;
  }
  if (status.type() != std::filesystem::file_type::not_found) {
    fprintf(stderr, "Band output must be a new directory: %s\n",
            icSanitizeConsoleText(requested).c_str());
    return false;
  }
  if (!icSpecSepCreateStagingDirectory(m_requested, m_staging)) {
    fprintf(stderr, "Cannot create a staging directory beside %s\n",
            icSanitizeConsoleText(requested).c_str());
    return false;
  }
#if defined(_WIN32)
  // Own the directory handle through publication. Omitting FILE_SHARE_DELETE
  // prevents another opener from replacing this directory while bands are written.
  HANDLE handle = CreateFileW(m_staging.c_str(), DELETE | FILE_READ_ATTRIBUTES,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                              FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
  if (handle != INVALID_HANDLE_VALUE) {
    m_handle = handle;
    return true;
  }
#else
  m_fd = open(m_staging.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
  if (m_fd >= 0)
    return true;
#endif
  fprintf(stderr, "Cannot open band staging directory for %s\n",
          icSanitizeConsoleText(requested).c_str());
  std::filesystem::remove(m_staging, error);
  m_staging.clear();
  return false;
}

bool CSpecSepBandDirectory::BeginIfd(unsigned int zeroBasedIfd)
{
  if (m_staging.empty() || !m_activeIfd.empty() || zeroBasedIfd > 4095)
    return false;
  char name[16];
  snprintf(name, sizeof(name), "ifd_%04u", zeroBasedIfd);
#if defined(_WIN32)
  const std::filesystem::path child = m_staging / name;
  m_ifdHandles.push_back(nullptr);
  m_ifdIdentities.emplace_back();
  m_ifds.push_back(child);
  if (!CreateDirectoryW(child.c_str(), nullptr)) {
    m_ifds.pop_back();
    m_ifdIdentities.pop_back();
    m_ifdHandles.pop_back();
    return false;
  }
  BY_HANDLE_FILE_INFORMATION info = {};
  HANDLE handle = openPinnedIfdDirectory(child, info);
  if (!handle) {
    RemoveDirectoryW(child.c_str());
    m_ifds.pop_back();
    m_ifdIdentities.pop_back();
    m_ifdHandles.pop_back();
    return false;
  }
  m_ifdHandles.back() = handle;
  m_ifdIdentities.back() = {info.dwVolumeSerialNumber,
                            info.nFileIndexHigh, info.nFileIndexLow};
#else
  if (m_fd < 0)
    return false;
  m_ifds.emplace_back(name);
  // The private staging parent protects this child until publication.
  if (mkdirat(m_fd, name, 0775) != 0) {
    m_ifds.pop_back();
    return false;
  }
  m_activeFd = openat(m_fd, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
  if (m_activeFd < 0) {
    unlinkat(m_fd, name, AT_REMOVEDIR);
    m_ifds.pop_back();
    return false;
  }
#endif
  m_activeIfd = name;
  return true;
}

void CSpecSepBandDirectory::EndIfd()
{
#if !defined(_WIN32)
  if (m_activeFd >= 0) {
    close(m_activeFd);
    m_activeFd = -1;
  }
#endif
  m_activeIfd.clear();
}

TIFF *CSpecSepBandDirectory::OpenBand(unsigned int oneBasedBand, bool bigTiff,
                                      std::string &displayPath)
{
  if (m_staging.empty())
    return nullptr;
  const auto name = "band_" + std::to_string(oneBasedBand);
  const std::filesystem::path path = m_staging / m_activeIfd / name;
  displayPath = path.string();
#if defined(_WIN32)
  // Reserve cleanup bookkeeping before opening the raw handle; vector growth
  // cannot then throw while ownership is between CreateFileW and libtiff.
  m_bandIfdIndices.push_back(m_activeIfd.empty() ? static_cast<size_t>(-1) :
                             m_ifds.size() - 1);
  m_bands.push_back(path);
  HANDLE handle = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE,
                              0, nullptr,
                              CREATE_NEW, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT,
                              nullptr);
  if (handle == INVALID_HANDLE_VALUE) {
    const std::error_code error(static_cast<int>(GetLastError()), std::system_category());
    m_bands.pop_back();
    m_bandIfdIndices.pop_back();
    fprintf(stderr, "Cannot create staged band_%u: %s\n", oneBasedBand,
            icSanitizeConsoleText(error.message()).c_str());
    return nullptr;
  }
  TIFF *tiff = TIFFClientOpen(displayPath.c_str(), bigTiff ? "w8" : "w",
                              static_cast<thandle_t>(handle), winTiffRead,
                              winTiffWrite, winTiffSeek, winTiffClose, winTiffSize,
                              winTiffMap, winTiffUnmap);
  if (!tiff)
    CloseHandle(handle);
  return tiff;
#else
  const int directoryFd = m_activeIfd.empty() ? m_fd : m_activeFd;
  if (directoryFd < 0)
    return nullptr;
  m_bands.emplace_back(m_activeIfd / name);
  // Preserve group write under the caller's umask, but never allow world write.
  const int fd = openat(directoryFd, name.c_str(),
                        O_RDWR | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0664);
  if (fd < 0) {
    const std::error_code error(errno, std::generic_category());
    m_bands.pop_back();
    fprintf(stderr, "Cannot create staged band_%u: %s\n", oneBasedBand,
            icSanitizeConsoleText(error.message()).c_str());
    return nullptr;
  }
  TIFF *tiff = TIFFFdOpen(fd, displayPath.c_str(), bigTiff ? "w8" : "w");
  if (!tiff)
    close(fd);
  return tiff;
#endif
}

CSpecSepBandDirectory::~CSpecSepBandDirectory()
{
  EndIfd();
#if defined(_WIN32)
  if (!m_handle)
    return;
  if (!m_staging.empty()) {
    for (size_t i = 0; i < m_bands.size(); ++i) {
      const size_t child = m_bandIfdIndices[i];
      if (child == static_cast<size_t>(-1) ||
          (child < m_ifdHandles.size() && m_ifdHandles[child]))
        DeleteFileW(m_bands[i].c_str());
    }
    for (void *&rawHandle : m_ifdHandles) {
      HANDLE handle = static_cast<HANDLE>(rawHandle);
      if (!handle)
        continue;
      FILE_DISPOSITION_INFO childDisposition = {};
      childDisposition.DeleteFile = TRUE;
      if (!SetFileInformationByHandle(handle, FileDispositionInfo,
                                      &childDisposition, sizeof(childDisposition)))
        fprintf(stderr, "Warning: unable to remove staged IFD directory.\n");
      CloseHandle(handle);
      rawHandle = nullptr;
    }
    FILE_DISPOSITION_INFO info = {};
    info.DeleteFile = TRUE;
    if (!SetFileInformationByHandle(m_handle, FileDispositionInfo, &info, sizeof(info)))
      fprintf(stderr, "Warning: unable to remove band staging directory.\n");
  }
  CloseHandle(m_handle);
#else
  if (m_fd < 0)
    return;
  if (!m_staging.empty()) {
    for (const auto &band : m_bands) {
      const auto child = band.parent_path();
      if (child.empty())
        unlinkat(m_fd, band.c_str(), 0);
      else {
        const int childFd = openat(m_fd, child.c_str(),
                                   O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        if (childFd >= 0) {
          unlinkat(childFd, band.filename().c_str(), 0);
          close(childFd);
        }
      }
    }
    for (const auto &child : m_ifds)
      unlinkat(m_fd, child.c_str(), AT_REMOVEDIR);
    if (!isStagingDirectory(m_fd, m_staging) || rmdir(m_staging.c_str()) != 0)
      fprintf(stderr, "Warning: unable to remove band staging directory.\n");
  }
  close(m_fd);
#endif
}

bool CSpecSepBandDirectory::Publish()
{
  EndIfd();
  // Plain POSIX rename may replace an existing empty directory. Each native
  // operation below combines the absence check and rename in one operation.
  std::error_code error;
#if defined(_WIN32)
  // Windows may refuse a parent rename while a child handle denies delete.
  // Keep each child pinned until this final step; on failure, re-pin only the
  // same non-reparse directory before cleanup uses its child paths.
  const std::wstring target = std::filesystem::absolute(m_requested).native();
  if (target.size() <= (MAXDWORD - sizeof(FILE_RENAME_INFO)) / sizeof(wchar_t)) {
    const DWORD nameBytes = static_cast<DWORD>(target.size() * sizeof(wchar_t));
    const DWORD size = static_cast<DWORD>(sizeof(FILE_RENAME_INFO)) + nameBytes;
    std::vector<unsigned char> buffer(size, 0);
    auto *info = reinterpret_cast<FILE_RENAME_INFO *>(buffer.data());
    info->ReplaceIfExists = FALSE;
    info->FileNameLength = nameBytes;
    memcpy(info->FileName, target.data(), nameBytes);
    for (void *&rawHandle : m_ifdHandles) {
      if (rawHandle)
        CloseHandle(static_cast<HANDLE>(rawHandle));
      rawHandle = nullptr;
    }
    if (!SetFileInformationByHandle(m_handle, FileRenameInfo, info, size))
      error.assign(static_cast<int>(GetLastError()), std::system_category());
  }
  else
    error = std::make_error_code(std::errc::filename_too_long);
#else
  if (!isStagingDirectory(m_fd, m_staging)) {
    fputs("Cannot publish bands: staging directory identity changed or became inaccessible.\n", stderr);
    return false;
  }
  if (!applyPublishedMode(m_fd)) {
    const std::error_code modeError(errno, std::generic_category());
    fprintf(stderr, "Cannot set permissions for new band directory %s: %s\n",
            icSanitizeConsoleText(m_requested.string()).c_str(),
            icSanitizeConsoleText(modeError.message()).c_str());
    return false;
  }
#if defined(__linux__) && defined(SYS_renameat2) && defined(RENAME_NOREPLACE)
  if (syscall(SYS_renameat2, AT_FDCWD, m_staging.c_str(), AT_FDCWD,
              m_requested.c_str(), RENAME_NOREPLACE) != 0)
    error.assign(errno, std::generic_category());
#elif defined(__APPLE__) && defined(RENAME_EXCL)
  if (renamex_np(m_staging.c_str(), m_requested.c_str(), RENAME_EXCL) != 0)
    error.assign(errno, std::generic_category());
#elif defined(__EMSCRIPTEN__) && !defined(__wasm_atomics__)
  const int result = icSpecSepPublishMemfs(m_staging.c_str(), m_requested.c_str(),
                                           EEXIST, ENOTSUP, EIO);
  if (result)
    error.assign(result, std::generic_category());
#else
  error = std::make_error_code(std::errc::operation_not_supported);
#endif
#endif
  if (error) {
#if defined(_WIN32)
    for (size_t i = 0; i < m_ifds.size(); ++i) {
      BY_HANDLE_FILE_INFORMATION info = {};
      HANDLE handle = openPinnedIfdDirectory(m_ifds[i], info);
      const ChildIdentity &identity = m_ifdIdentities[i];
      if (handle && info.dwVolumeSerialNumber == identity.volume &&
          info.nFileIndexHigh == identity.indexHigh &&
          info.nFileIndexLow == identity.indexLow)
        m_ifdHandles[i] = handle;
      else if (handle)
        CloseHandle(handle);
    }
#endif
    fprintf(stderr, "Cannot publish new band directory %s: %s\n",
            icSanitizeConsoleText(m_requested.string()).c_str(),
            icSanitizeConsoleText(error.message()).c_str());
#if !defined(_WIN32)
    if (error == std::errc::invalid_argument || error == std::errc::function_not_supported ||
        error == std::errc::operation_not_supported)
      fputs("Use a filesystem supporting atomic directory rename without replacement.\n", stderr);
#endif
    return false;
  }
  m_staging.clear();
  return true;
}
