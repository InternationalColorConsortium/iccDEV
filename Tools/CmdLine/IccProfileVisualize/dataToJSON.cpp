//
//  dataToJSON.cpp
//      convert generic data to JSON
//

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
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <string>
#include "IccCmdLineUtil.h"
#include "vizShared.hpp"
#include "errorLog.hpp"
#include "dataToJSON.hpp"

static std::string remove_extension(const std::string &filename)
{
  size_t lastdot = filename.find_last_of(".");
  if (lastdot == std::string::npos || lastdot == 0)
    return filename;
  return filename.substr(0, lastdot);
}

static std::string remove_path(const std::string &filename)
{
  size_t separator = filename.find_last_of("/\\");
  return separator == std::string::npos ? filename : filename.substr(separator + 1);
}

static bool writePoint(std::ostream &out, const namedXY &point)
{
  if (!std::isfinite(point.x) || !std::isfinite(point.y))
    return false;
  out << "{\"name\": \"" << icJsonEscape(point.name)
      << "\", \"x\": " << point.x << ", \"y\": " << point.y << "}";
  return true;
}

static bool writePoint(std::ostream &out, const namedLAB &point)
{
  if (!std::isfinite(point.L) || !std::isfinite(point.a) || !std::isfinite(point.b))
    return false;
  out << "{\"name\": \"" << icJsonEscape(point.name)
      << "\", \"L\": " << point.L << ", \"a\": " << point.a << ", \"b\": " << point.b << "}";
  return true;
}

static bool writePoint(std::ostream &out, const point2D &point)
{
  if (!std::isfinite(point.x) || !std::isfinite(point.y))
    return false;
  out << "{\"x\": " << point.x << ", \"y\": " << point.y << "}";
  return true;
}

template<typename List>
static bool writePoints(std::ostream &out, const List &points)
{
  out << "[";
  for (size_t i = 0; i < points.size(); ++i) {
    out << (i ? ",\n" : "\n");
    if (!writePoint(out, points[i]))
      return false;
  }
  out << "]";
  return true;
}

template<typename Plot>
static bool writeNamedPlot(std::ostream &out, const Plot &plot)
{
  out << "\"" << icJsonEscape(plot.object_name) << "\": {\n"
      << "\"type\": \"" << plot.getDataType() << "\",\n"
      << "\"label\": \"" << icJsonEscape(plot.object_label) << "\",\n"
      << "\"printLabels\": " << plot.printLabels << ",\n"
      << "\"unconnected_points\": ";
  if (!writePoints(out, plot.points_unconnected))
    return false;
  out << ",\n\"connected_points\": ";
  if (!writePoints(out, plot.points_connected))
    return false;
  out << "\n}";
  return true;
}

static bool writeImage(std::ostream &out, const imageData &image)
{
  if (!image.data || image.depth <= 0 || image.depth % 8 != 0)
    return false;
  size_t bytes = static_cast<size_t>(image.depth / 8);
  for (int dim : {image.width, image.height, image.channels}) {
    if (dim <= 0 || bytes > SIZE_MAX / static_cast<size_t>(dim))
      return false;
    bytes *= static_cast<size_t>(dim);
  }

  out << "\"" << icJsonEscape(remove_path(image.object_name)) << "\": {\n"
      << "\"type\": \"" << image.getDataType() << "\",\n"
      << "\"width\": " << image.width << ",\n"
      << "\"height\": " << image.height << ",\n"
      << "\"channels\": " << image.channels << ",\n"
      << "\"depth\": " << image.depth << ",\n"
      << "\"mode\": " << image.mode << ",\n"
      << "\"isFloatingPoint\": " << image.isFloatingPoint << ",\n"
      << "\"hexData\": \"";
  static const char hex[] = "0123456789abcdef";
  for (size_t i = 0; i < bytes; ++i) {
    out.put(hex[image.data[i] >> 4]);
    out.put(hex[image.data[i] & 15]);
  }
  out << "\"\n}";
  return true;
}

static bool writePage(std::ostream &out, const dataAbstractionBase *page)
{
  if (const auto *xy = dynamic_cast<const xyPlotData *>(page))
    return writeNamedPlot(out, *xy);
  if (const auto *ab = dynamic_cast<const abPlotData *>(page))
    return writeNamedPlot(out, *ab);
  if (const auto *image = dynamic_cast<const imageData *>(page))
    return writeImage(out, *image);
  if (const auto *lut = dynamic_cast<const lutPlotData *>(page)) {
    out << "\"" << icJsonEscape(lut->object_name) << "\": {\n"
        << "\"type\": \"" << lut->getDataType() << "\",\n"
        << "\"label\": \"" << icJsonEscape(lut->object_label) << "\",\n"
        << "\"isIdentity\": " << lut->isIdentity << ",\n"
        << "\"points\": ";
    if (!writePoints(out, lut->points))
      return false;
    out << "\n}";
    return true;
  }
  return false;
}

static bool WriteJSONTextFile(FILE* outFile, const std::string& text)
{
  bool failed = false;

  if (!outFile)
    return false;

  if (!text.empty() && fwrite(text.data(), 1, text.size(), outFile) != text.size())
    failed = true;

  if (!icFlushAndClose(outFile))
    failed = true;

  return !failed;
}

/******************************************************************************/

size_t outputDataToJSON( profileVisualizationData &data, const std::string &basename )
{
  if (data.pages.size() == 0)
    return 0;

  std::string JSONPath = remove_extension(basename) + "_data.json";
  std::ostringstream out;
  out.exceptions(std::ios::badbit | std::ios::failbit);

  out.imbue(std::locale::classic());
  out << std::boolalpha << std::setprecision(std::numeric_limits<float>::max_digits10);
  out << "{\n"
      << "\"format\": \"iccProfileVisualizationData\",\n"
      << "\"version\": 1,\n"
      << "\"input\": \"" << icJsonEscape(basename) << "\",\n"
      << "\"name\": \"" << icJsonEscape(data.name) << "\",\n"
      << "\"pageCount\": " << data.pages.size() << ",\n"
      << "\"pageArray\": [\n";

  // Each page owns its name key, so repeated names remain distinct and ordered.
  for (size_t i = 0; i < data.pages.size(); ++i) {
    if (i)
      out << ",\n";
    out << "{";
    if (!writePage(out, data.pages[i])) {
      LogAnError(stderr, "%s: unable to serialize JSON page %zu\n", basename.c_str(), i + 1);
      return 0;
    }
    out << "}";
  }
  out << "\n]\n}\n";

  // Finish allocating the serialized text before opening the output file.
  std::string text = out.str();
  FILE* outFile = icOpenRegularWriteTextFile(JSONPath.c_str());
  if (!outFile) {
    LogAnError(stderr, "JSON writing error in '%s': unable to open regular output file\n", JSONPath.c_str());
    return 0;
  }
  if (!WriteJSONTextFile(outFile, text)) {
    LogAnError(stderr, "JSON writing error in '%s': unable to write regular output file\n", JSONPath.c_str());
    return 0;
  }

  return data.pages.size();

}   // end outputDataToJSON()

/******************************************************************************/
/******************************************************************************/
