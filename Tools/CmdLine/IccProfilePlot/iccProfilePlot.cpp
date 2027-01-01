/*
  File:     iccProfilePlot.cpp

  Contains: Console app that exposes IccVizModel  -  the data-first profile
            visualization API. It lists the visualizations a profile supports
            and emits each one as DATA (graphs as 2-D point series + axis hints;
            the nD CLUT lattice as ICC-normalized raster samples), so a caller
            can draw/colour-manage them however it likes.

  Version:  V1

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
#include "IccVizModel.hpp"
#include "IccProfile.h"
#include "IccProfLibVer.h"
#include "IccCmdLineUtil.h"   // icOpenRegularWriteBinaryFile — safe output open

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "IccFileUtil.h"

// -- tiny hand-rolled JSON emitter (no third-party deps, like IccPawgReport) --

static std::string jstr(const std::string& s) {
  // The shared escaper: a name from the profile need not be UTF-8, and its raw
  // bytes made the document undecodable (#3121).
  return "\"" + icJsonEscape(s) + "\"";
}

// The bytes of s in hex if it is not UTF-8, otherwise empty.
static std::string nonUtf8Hex(const char* s) {
  static const char digits[] = "0123456789abcdef";
  std::string hex;
  bool valid = true;
  for (const unsigned char* p = (const unsigned char*)s; *p; ++p) {
    hex += digits[*p >> 4];
    hex += digits[*p & 0xf];
  }
  for (const unsigned char* p = (const unsigned char*)s; *p && valid; ) {
    unsigned int cp = 0;
    const int len = *p < 0x80 ? 1 : icDecodeUtf8(p, &cp);
    valid = len > 0;
    p += len;
  }
  return valid ? std::string() : hex;
}

static std::string jnum(double v) {
  if (std::isnan(v) || std::isinf(v)) return "null";
  char buf[32];
  std::snprintf(buf, sizeof buf, "%g", v);
  return std::string(buf);
}

static const char* outputStr(iccviz::Output o) {
  return o == iccviz::Output::Raster ? "raster" : "graph";
}
static const char* roleStr(iccviz::Role r) {
  return r == iccviz::Role::Hint ? "hint" : "primary";
}
static const char* shapeStr(iccviz::Shape s) {
  switch (s) {
    case iccviz::Shape::ClosedPath: return "closedPath";
    case iccviz::Shape::Scatter:    return "scatter";
    default:                        return "polyline";
  }
}

// -- emitters -----------------------------------------------------------------

static void printList(const std::vector<iccviz::Descriptor>& descs) {
  std::printf("[");
  for (size_t i = 0; i < descs.size(); ++i) {
    const auto& d = descs[i];
    std::printf("%s{\"kind\":%u,\"output\":\"%s\",\"id\":%s,\"title\":%s}",
                i ? "," : "",
                static_cast<unsigned>(d.kind), outputStr(d.output),
                jstr(d.id).c_str(), jstr(d.title).c_str());
  }
  std::printf("]\n");
}

static void printGraph(const iccviz::Graph& g) {
  std::string s = "{";
  s += "\"title\":" + jstr(g.title);
  s += ",\"description\":" + jstr(g.description);
  auto axis = [](const iccviz::Axis& a) {
    return std::string("{\"label\":") + jstr(a.label) +
           ",\"min\":" + jnum(a.minHint) + ",\"max\":" + jnum(a.maxHint) +
           ",\"equalAspect\":" + (a.equalAspect ? "true" : "false") + "}";
  };
  s += ",\"xAxis\":" + axis(g.xAxis);
  s += ",\"yAxis\":" + axis(g.yAxis);
  s += ",\"series\":[";
  for (size_t si = 0; si < g.series.size(); ++si) {
    const auto& ser = g.series[si];
    if (si) s += ",";
    s += "{\"id\":" + jstr(ser.id) + ",\"name\":" + jstr(ser.name);
    s += ",\"role\":\"" + std::string(roleStr(ser.role)) + "\"";
    s += ",\"shape\":\"" + std::string(shapeStr(ser.shape)) + "\"";
    s += ",\"colorHint\":" + jstr(ser.colorHint);
    s += ",\"auxKind\":" + jstr(ser.auxKind);
    s += ",\"points\":[";
    for (size_t i = 0; i < ser.verts.size(); ++i) {
      if (i) s += ",";
      s += jnum(ser.verts[i].x) + "," + jnum(ser.verts[i].y);
    }
    s += "],\"labels\":[";
    bool firstLabel = true;
    for (size_t i = 0; i < ser.verts.size(); ++i) {
      const auto& v = ser.verts[i];
      if (v.label.empty() && std::isnan(v.aux)) continue;
      if (!firstLabel) s += ",";
      firstLabel = false;
      s += "{\"i\":" + std::to_string(i);
      if (!v.label.empty()) s += ",\"t\":" + jstr(v.label);
      if (!std::isnan(v.aux)) s += ",\"a\":" + jnum(v.aux);
      s += "}";
    }
    s += "]}";
  }
  s += "]}";
  std::printf("%s\n", s.c_str());
}

// Returns true on full success. When a raw output file was requested but could
// not be opened or fully written, the JSON still carries an "error" field for
// human consumers, but we also report false so main() can exit nonzero -- an
// automated consumer must not treat a missing raw dump as success (#1550 QA
// Finding 2, CWE-252). With no outFile requested, there is nothing to fail.
static bool printRaster(const iccviz::Raster& r, const char* outFile) {
  bool ok = true;
  std::printf("{\"width\":%d,\"height\":%d,\"channels\":%d,\"bitsPerChannel\":%d,"
              "\"photometric\":%d,\"normalizedICC\":%s",
              r.width, r.height, r.channels, r.bitsPerChannel, r.photometric,
              r.normalizedICC ? "true" : "false");
  if (outFile) {
    // Dump the raw, interleaved sample buffer to a side file so the JSON on
    // stdout stays small (it only carries the path + byte count). Open through
    // the shared helper, which creates the file with open(O_CREAT, 0644) after a
    // regular-file check -- never world-writable and not following a symlink to
    // an existing special file (CWE-732, CWE-59), matching the Mini{TIFF,PDF}
    // writers instead of a bare fopen().
    FILE* f = icOpenRegularWriteBinaryFile(outFile);
    if (f) {
      // Verify the write fully succeeded: a short or failed fwrite must be
      // surfaced as an error rather than reported as a good dump (CWE-252).
      size_t nWritten = std::fwrite(r.samples.data(), 1, r.samples.size(), f);
      ok = (nWritten == r.samples.size());
      // A failure flushing/closing the stream also invalidates the dump.
      if (std::fclose(f) != 0) ok = false;
      if (ok) {
        std::printf(",\"samplesFile\":%s,\"sampleBytes\":%zu",
                    jstr(outFile).c_str(), r.samples.size());
        // JSON text cannot hold a path that is not UTF-8, so give its bytes too.
        const std::string hex = nonUtf8Hex(outFile);
        if (!hex.empty())
          std::printf(",\"samplesFileHex\":\"%s\"", hex.c_str());
      }
      else
        std::printf(",\"error\":\"failed to write output file\"");
    } else {
      ok = false;
      std::printf(",\"error\":\"could not open output file\"");
    }
  } else {
    std::printf(",\"sampleBytes\":%zu", r.samples.size());
  }
  std::printf("}\n");
  return ok;
}

static void usage() {
  std::printf(
    "Usage:\n"
    "  iccProfilePlot <profile.icc> list\n"
    "  iccProfilePlot <profile.icc> graph  <id>\n"
    "  iccProfilePlot <profile.icc> raster <id> [out.raw]\n"
    "\n"
    "  list   - JSON array of available visualizations {kind,output,id,title}\n"
    "  graph  - JSON for one graph (2-D point series + axis hints)\n"
    "  raster - JSON geometry for one CLUT image; with out.raw, writes the\n"
    "           row-major, channel-interleaved ICC-normalized samples.\n"
    "           samplesFileHex is added if that path is not UTF-8.\n"
    "iccProfilePlot built with IccProfLib version " ICCPROFLIBVER "\n");
}

int main(int argc, char* argv[]) {
  if (argc > 1 && (!strcmp(argv[1], "-h") || !strcmp(argv[1], "--help"))) {
    usage();
    return 0;
  }
  if (argc < 3) { usage(); return argc < 2 ? 0 : 1; }

  const char* path = argv[1];
  const std::string cmd = argv[2];

  CIccProfile* pIcc = OpenIccProfile(path);
  if (!pIcc) {
    // #2414: the operand is echoed here, so a path carrying terminal control
    // sequences reached the console verbatim (#2406).  The JSON writer below
    // uses jstr() for its own sink.
    std::fprintf(stderr, "Unable to parse '%s' as an ICC profile.\n",
                 icSanitizeConsoleText(path).c_str());
    return 2;
  }

  // CLI: keep IccVizModel's default (not-silent) stderr echo, and give it the
  // profile filename so its diagnostics read "<file>: ..." like iccProfileVisualize.
  std::string base = path;
  size_t slash = base.find_last_of("/\\");
  if (slash != std::string::npos) base = base.substr(slash + 1);
  iccviz::SetDiagnosticContext(base);

  // -- worked example of the IccVizModel API (mirrors the usage guide in
  //    IccVizModel.hpp) -------------------------------------------------------
  // The three commands below correspond to the three steps a consumer takes.
  // A report generator (PDF, SVG, an interactive UI) follows the SAME shape:
  // enumerate once, then for each Descriptor branch on its `output` and render
  // it  -  drawing the returned Graph/Raster data with whatever toolkit it owns.
  int rc = 0;
  if (cmd == "list") {
    // STEP 2  -  discover. Enumerate() returns one Descriptor per available
    // visualization (its `kind`, `output` and the `id` used to render it). A
    // PDF generator would walk exactly this list to lay out its pages.
    printList(iccviz::Enumerate(pIcc));
  } else if (cmd == "graph" && argc >= 4) {
    // STEP 3a  -  render a graph. For a Descriptor whose output == Output::Graph,
    // RenderGraph() returns point-series + axis hints; here we serialize them,
    // but a PDF generator would stroke each Series into a chart instead.
    auto res = iccviz::RenderGraph(pIcc, argv[3]);   // diagnostics auto-echo to stderr
    if (!res.ok) {
      if (res.diagnostics.empty()) std::fprintf(stderr, "%s: %s\n", icSanitizeConsoleText(base.c_str()).c_str(), icSanitizeConsoleText(res.error.c_str()).c_str());
      rc = 3;
    } else printGraph(res.graph);
  } else if (cmd == "raster" && argc >= 4) {
    // STEP 3b  -  render a raster. For a Descriptor whose output == Output::Raster
    // (the nD CLUT), RenderRaster() returns ICC-normalized samples + geometry;
    // a PDF generator would colour-manage and embed them as an image.
    auto res = iccviz::RenderRaster(pIcc, argv[3]);
    if (!res.ok) {
      if (res.diagnostics.empty()) std::fprintf(stderr, "%s: %s\n", icSanitizeConsoleText(base.c_str()).c_str(), icSanitizeConsoleText(res.error.c_str()).c_str());
      rc = 3;
    } else if (!printRaster(res.raster, argc >= 5 ? argv[4] : nullptr)) {
      // Render succeeded but the requested raw dump could not be written;
      // exit nonzero so callers don't silently miss the output file (#1550).
      rc = 4;
    }
  } else {
    usage();
    rc = 1;
  }

  delete pIcc;
  return rc;
}
