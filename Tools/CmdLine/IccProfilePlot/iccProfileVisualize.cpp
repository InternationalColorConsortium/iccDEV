/*
  File:     iccProfileVisualize.cpp

  Contains:   Console app to output LUTs as images and PDF plots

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
#include <cstdio>
#include <iostream>
#include <fstream>
#include <cstring>
#include <cmath>
#include <limits>
#include <string>
#include <vector>
#include <memory>
#include <algorithm>
#include "IccProfile.h"
#include "IccTag.h"
#include "IccUtil.h"
#include "IccProfLibVer.h"
#include "IccCmdLineUtil.h"
#include "MiniTIFF.hpp"
#include "MiniSVG.hpp"
#include "MiniPDF.hpp"
#include "spectralLocus.hpp"
#include "IccVizModel.hpp"   // data-first visualization engine (graphs + raster)

// #define MEMORY_LEAK_CHECK to enable C RTL memory leak checking (slow!)
#define MEMORY_LEAK_CHECK

#if defined(_WIN32) || defined(WIN32)
#include <crtdbg.h>
#elif defined(__GLIBC__)
#include <mcheck.h>
#endif

/******************************************************************************/

// NOTE - ccox - multipage SVG doesn't work, but we may want to use SVG for UI drawing.
// So I'm keeping the code, but disabling output.
#ifndef USE_SVG
#define USE_SVG     false
#endif

/******************************************************************************/

#ifndef M_SQRT2
#define M_SQRT2  1.41421356237309504880168872420969808
#endif
#ifndef M_PI
#define M_PI  3.14159265358979323846264338327950288
#endif

/******************************************************************************/

// Cross product 2 vectors from O to A and B
// Returns a positive value, if OAB makes a counter-clockwise turn,
// negative for clockwise turn, and zero if the points are collinear.
float cross(const point2D &O, const point2D &A, const point2D &B)
{
  return (A.x - O.x) * (B.y - O.y) - (A.y - O.y) * (B.x - O.x);
}

/******************************************************************************/

// Returns a list of points on the convex hull from the set of input points.
// Duplicate points and colinear points are removed.
// Monotone chain algorithm  O(NlogN+2N)
// NOTE - Could be abstracted to any random access container
template <typename P>
std::vector<P> convex_hull2D(std::vector<P> points_in)
{
  size_t n = points_in.size();

  if (n <= 3)
    return points_in;

  std::vector<P> result(2*n); // worst case storage

  // Sort points
  std::sort( points_in.begin(), points_in.end() );

  // Build lower hull
  size_t k = 0;
  for (size_t i = 0; i < n; ++i) {
    while (k >= 2 && cross(result[k-2], result[k-1], points_in[i]) <= 0)
      k--;
    result[k++] = points_in[i];
  }

  // Build upper hull
  for (size_t i = n-1, t = k+1; i > 0; --i) {
    while (k >= t && cross(result[k-2], result[k-1], points_in[i-1]) <= 0)
      k--;
    result[k++] = points_in[i-1];
  }

  result.resize(k-1);
  return result;
}

/******************************************************************************/

#if USE_SVG
static
void DrawAxisSVG( SVGOut &svgfile, const point2D &basepoint, const point2D &range,
        const point2D &tickLength, const std::string &label )
{
  // main line
  svgfile.AddLine( basepoint, basepoint+range );

  // big marks for 0.0, 0.5, and 1.0
  point2D start0 = basepoint;
  svgfile.AddLine( start0, start0+tickLength );
  point2D start1 = basepoint + range;
  svgfile.AddLine( start1, start1+tickLength );
  point2D start2 = basepoint + range*0.5f;
  svgfile.AddLine( start2, start2+tickLength );

  // small marks for each tenth that isn't 0.5
  for (int i = 1; i < 10; ++i) {
    if (i == 5) continue;
    point2D startN = basepoint + range*(i/10.0f);
    svgfile.AddLine( startN, startN+tickLength*0.5f);
  }

  // small marks for each hundredth
  for (int i = 1; i < 100; ++i) {
    if ((i % 10) == 0) continue;
    point2D startN = basepoint + range*(i/100.0f);
    svgfile.AddLine( startN, startN+tickLength*0.25f);
  }

  // label near halfway
  std::string font = "Arial";
  std::string style = "Regular";
  std::string align = "Center";
  point2D labelPt = basepoint + range*0.5f + tickLength*2.0f;
  float rotation = (range.x == 0.0) ? 90 : 0;   // horiz or vertical
  svgfile.AddText( labelPt.x, labelPt.y, label, 14, font, style, align, rotation );
}
#endif  // USE_SVG

/******************************************************************************/

enum TextAlignment {
    kTextAlignLeft = 0,
    kTextAlignCenter = 1,
    kTextAlignRight = 2
};

static
std::string AddGraphLabels( const point2D &basepoint, bool isVertical,
        const point2D &tickLength, float labelSize, const std::string &text,
        TextAlignment align = kTextAlignCenter )
{
  std::ostringstream commands;

  float textWidth = labelSize * 0.6f * text.size(); // very approximate, not using font metrics
  float textHalf = 0.5f * textWidth;

  point2D position(0,0);
  switch(align) {
    default:
    case kTextAlignLeft:
        // do nothing
        break;

    case kTextAlignCenter:
        position = point2D(-textHalf,0);
        break;

    case kTextAlignRight:
        position = point2D(-textWidth,0);
        break;
  }

  point2D pt00 = basepoint;
  commands << "BT /F1 " << labelSize << " Tf ";
  if (isVertical) {
    std::swap(position.x,position.y);
    pt00 += tickLength*1.25f + position;
    commands << "0 " << 1 << " " << -1 << " 0 " << pt00 << " Tm ";
  }
  else {
    pt00 += tickLength + position - point2D(0,labelSize);
    commands << pt00 << " Td ";
  }
  commands << "(" << icPdfEscape(text) << ") Tj ET\n";

  return commands.str();
}

/******************************************************************************/

static
std::string DrawAxisPDF( const point2D &basepoint, const point2D &range,
        const point2D &tickLength, const point2D &fullLength, float labelSize, const std::string &label,
        bool drawIdentity = true,
        const std::string &tickStart = "0", const std::string &tickMid = "50%", const std::string &tickEnd = "100%" )
{
  std::ostringstream commands;

  // save gstate
  commands << "q\n";

  // grid behind major axes
  commands << "0.05 0 0 0 K\n";
  for (int i = 1; i <= 100; ++i) {
    if ((i % 10) == 0) continue;
    point2D startN = basepoint + range*(i/100.0f);
    commands << startN << " m " << (startN+fullLength) << " l S\n";
  }
  commands << "0.1 0 0 0 K\n";
  for (int i = 1; i <= 10; ++i) {
    point2D startN = basepoint + range*(i/10.0f);
    commands << startN << " m " << (startN+fullLength) << " l S\n";
  }
  // identity line: only meaningful for input/output plots where y==x. The
  // neutral-axis graph (L* vs % ink) has no such relationship, so callers
  // suppress it via drawIdentity=false.
  if (drawIdentity)
    commands << basepoint << " m " << (basepoint+fullLength+range) << " l S\n";
  // end colored grid, grestore, gsave
  commands << "Q q\n";

  // main line
  commands << basepoint << " m " << (basepoint+range) << " l S\n";

  // big marks for 0.0, 0.5, and 1.0
  point2D start0 = basepoint;
  commands << start0 << " m " << (start0+tickLength) << " l S\n";
  point2D start1 = basepoint + range;
  commands << start1 << " m " << (start1+tickLength) << " l S\n";
  point2D start2 = basepoint + range*0.5f;
  commands << start2 << " m " << (start2+tickLength) << " l S\n";

  // small marks for each tenth that isn't 0.5
  for (int i = 1; i < 10; ++i) {
    if (i == 5) continue;
    point2D startN = basepoint + range*(i/10.0f);
    commands << startN << " m " << (startN+tickLength*0.5) << " l S\n";
  }

  // small marks for each hundredth
  for (int i = 1; i < 100; ++i) {
    if ((i % 10) == 0) continue;
    point2D startN = basepoint + range*(i/100.0f);
    commands << startN << " m " << (startN+tickLength*0.25) << " l S\n";
  }

  // tick labels at the start / mid / end of the axis range. Defaults 0/50%/100%
  // suit input/output plots; callers override for reversed or non-percent axes
  // (e.g. the neutral-axis L* axis runs 100 -> 0 and is not a percentage).
  std::string zero(tickStart);
  std::string half(tickMid);
  std::string full(tickEnd);
  bool isVertical = (range.x == 0);
  commands << AddGraphLabels( basepoint, isVertical, tickLength, labelSize, zero );
  commands << AddGraphLabels( basepoint+0.5f*range, isVertical, tickLength, labelSize, half );
  commands << AddGraphLabels( basepoint+range, isVertical, tickLength, labelSize, full, kTextAlignRight );

  // IO label near 2/3
  commands << AddGraphLabels( basepoint + range*0.66, isVertical, tickLength, labelSize, label );

  // grestore at end
  commands << "Q\n";

  return commands.str();
}

/******************************************************************************/

static
void CreateAxesXobject( PDFWriter &pdfout )
{
  std::string commands;
  const float margin = 0.5f*inch2point;
  const float tickLength = 12.0f; // pt

  const float bottom = 0.0f;
  const float left = 0.0f;
  const float top = pdfout.PageHeight();
  const float right = pdfout.PageWidth();
  const Rect2D bounds ( left, right, bottom, top );

  // draw axes
  // horizontal
  const point2D basepoint( margin, bottom+margin );
  const point2D rangeX( right-2*margin, 0.0f );
  const point2D tickLengthX( 0, -tickLength );
  const point2D fullLengthX( 0, (top-margin) - (bottom+margin) );
  commands += DrawAxisPDF( basepoint, rangeX, tickLengthX, fullLengthX, 12.0f, "Input" );

  // vertical
  const point2D rangeY( 0.0, (top-2*margin) );
  const point2D tickLengthY( -tickLength, 0 );
  const point2D fullLengthY( (right-margin) - (left+margin), 0 );
  commands += DrawAxisPDF( basepoint, rangeY, tickLengthY, fullLengthY, 12.0f, "Output" );

  pdfout.AddXObject( bounds, commands, "Axes" );
}

/******************************************************************************/

// Axes frame for the neutral-axis inking graph. Identical geometry to the shared
// "Axes" xobject, but labelled for this plot: L* runs across (100 at white on the
// left down to 0 at black on the right, matching the sampled data) and % ink up.
// Built once and reused by every neutral-axis page (renderNeutralAxisGraph).
static
void CreateNeutralAxesXobject( PDFWriter &pdfout )
{
  std::string commands;
  const float margin = 0.5f*inch2point;
  const float tickLength = 12.0f; // pt

  const float bottom = 0.0f;
  const float left = 0.0f;
  const float top = pdfout.PageHeight();
  const float right = pdfout.PageWidth();
  const Rect2D bounds ( left, right, bottom, top );

  // horizontal L* axis
  const point2D basepoint( margin, bottom+margin );
  const point2D rangeX( right-2*margin, 0.0f );
  const point2D tickLengthX( 0, -tickLength );
  const point2D fullLengthX( 0, (top-margin) - (bottom+margin) );
  // L* runs 100 (left) -> 0 (right) and is not a percentage; no identity line.
  commands += DrawAxisPDF( basepoint, rangeX, tickLengthX, fullLengthX, 12.0f, "L* (100 to 0)",
                           /*drawIdentity=*/false, /*start=*/"100", /*mid=*/"50", /*end=*/"0" );

  // vertical % ink axis
  const point2D rangeY( 0.0, (top-2*margin) );
  const point2D tickLengthY( -tickLength, 0 );
  const point2D fullLengthY( (right-margin) - (left+margin), 0 );
  // % ink runs 0 (bottom) -> 100 (top): default tick labels are correct; only
  // suppress the identity diagonal.
  commands += DrawAxisPDF( basepoint, rangeY, tickLengthY, fullLengthY, 12.0f, "% ink",
                           /*drawIdentity=*/false );

  pdfout.AddXObject( bounds, commands, "NeutralAxes" );
}

/******************************************************************************/

struct XYColor
{
  XYColor (float xx, float yy) : x(xx), y(yy) {}

  bool operator<(const XYColor& o) const {
    if (x == o.x)
      return y < o.y;
    else
      return x < o.x;
  }

public:
  float x;
  float y;
};

float cross(const XYColor &O, const XYColor &A, const XYColor &B)
{
  return (A.x - O.x) * (B.y - O.y) - (A.y - O.y) * (B.x - O.x);
}

/******************************************************************************/

// https://en.wikipedia.org/wiki/Planckian_locus
// Bongsoon Kang; Ohak Moon; Changhee Hong; Honam Lee; Bonghwan Cho; Youngsun Kim (December 2002).
// "Design of Advanced Color Temperature Control System for HDTV Applications"
// Journal of the Korean Physical Society. 41 (6): 865-871. S2CID 4489377
static
XYColor approx_planck( double t )
{
  const double c3a = -0.2661239;
  const double c2a = -0.2343589;
  const double c1a =  0.8776956;
  const double c0a =  0.179910;

  const double c3b = -3.0258469;
  const double c2b =  2.1070379;
  const double c1b =  0.2226347;
  const double c0b =  0.240390;

  const double k3a = -1.1063814;
  const double k2a = -1.34811020;
  const double k1a =  2.18555832;
  const double k0a = -0.20219683;

  const double k3b = -0.9549476;
  const double k2b = -1.37418593;
  const double k1b =  2.09137015;
  const double k0b = -0.16748867;

  const double k3c =  3.0817580;
  const double k2c = -5.87338670;
  const double k1c =  3.75112997;
  const double k0c = -0.37001483;

  double t2 = t*t;
  double t3 = t*t*t;

  double x = 0.0;

  if (t < 4000.0) {
    x = c3a*(1e9/t3) + c2a*(1e6/t2) + c1a*(1e3/t) + c0a;
  } else {
    x = c3b*(1e9/t3) + c2b*(1e6/t2) + c1b*(1e3/t) + c0b;
  }

  double x2 = x*x;
  double x3 = x*x*x;

  double y = 0.0;

  if (t < 2222.0) {
    y = k3a*x3 + k2a*x2 + k1a*x + k0a;
  } else if (t < 4000.0) {
    y = k3b*x3 + k2b*x2 + k1b*x + k0b;
  } else {
    y = k3c*x3 + k2c*x2 + k1c*x + k0c;
  }

  return XYColor(x,y);
}

/******************************************************************************/

/*
label points for spectrum in nm
sorta, kinda evenly spaced, plus endpoints
 */
std::vector<int> locusLabelWavelengths =
{
  360,
  460, 450,
  470, 475, 480, 485, 490, 495, 500, 505, 510, 515,
  520, 530, 540, 550, 560, 570, 580, 590, 600, 610, 620,
  640,
  700
};

/******************************************************************************/

static
point2D spectrumLabelOffset( int nm, float textSize, TextAlignment &align )
{
// NOTE - Yes, I could create normal vectors from the locus points, etc.
// but this looks better with less math, and is much easier to debug.

  if (nm < 515) {
    // go left
    align = kTextAlignRight;
    return point2D( -2.0f, 0.0f );
  } else if (nm <= 520) {
    // go up
    align = kTextAlignCenter;
    return point2D( -3.0f, textSize*1.55f );
  } else {
    // go right
    align = kTextAlignLeft;
    return point2D( textSize*0.5, textSize );
  }

  // unreachable
}

/******************************************************************************/

// x range [ 0.00364, 0.73469 ]   for 2degree 1931 observer
// y range [ 0.00529, 0.83409 ]
// Fixed layout constant (not profile-derived): the xy chromaticity chart is
// drawn over [0, 0.85] in both axes. Used as a divisor below; it is a non-zero
// compile-time constant, so those divisions can never divide by zero.
const float chromaticityChartScale = 0.85f;

static
void CreateXYPlotXobject( PDFWriter &pdfout )
{
  std::ostringstream commands;
  float margin = 0.25*inch2point;

  const float fineIncrement = 0.01f;
  const float coarseIncrement = 0.1f;

  const float bottom = 0.0f;
  const float left = 0.0f;
  const float top = pdfout.PageHeight();
  const float right = pdfout.PageWidth();
  const Rect2D bounds ( left, right, bottom, top );
  const point2D basepoint( left+margin, bottom+margin );
  const point2D rangeX( right-left-2*margin, 0 );
  const point2D rangeY( 0, top-bottom-2*margin );


  // draw grid
  commands << "q\n";

  // vertical fine grid
  commands << "0.05 0 0 0 K\n";
  for (float i = 0.0f; i <= chromaticityChartScale; i += fineIncrement) {
    point2D startN = basepoint + i/chromaticityChartScale * rangeX;
    commands << startN << " m " << (startN+rangeY) << " l S\n";
  }
  // horizontal fine grid
  for (float i = 0.0f; i <= chromaticityChartScale; i += fineIncrement) {
    point2D startN = basepoint + i/chromaticityChartScale * rangeY;
    commands << startN << " m " << (startN+rangeX) << " l S\n";
  }

  // vertical coarse grid
  commands << "0.1 0 0 0 K\n";
  for (float i = 0.0f; i <= chromaticityChartScale; i += coarseIncrement) {
    point2D startN = basepoint + i/chromaticityChartScale * rangeX;
    commands << startN << " m " << (startN+rangeY) << " l S\n";
  }
  // horizontal coarse grid
  for (float i = 0.0f; i <= chromaticityChartScale; i += coarseIncrement) {
    point2D startN = basepoint + i/chromaticityChartScale * rangeY;
    commands << startN << " m " << (startN+rangeX) << " l S\n";
  }

  // end colored grid, grestore, gsave
  commands << "Q q\n";

  // spectral locus
  commands << "0.5 0.5 0 0 K\n";
  const point2D scaling = (rangeX + rangeY) / chromaticityChartScale;
  point2D firstPoint = basepoint + scaling * point2D( spectralLocus2degree[0].x , spectralLocus2degree[0].y );
  commands << firstPoint << " m\n";
  for (size_t k = 1; k < spectralLocus2degree.size(); ++k ) {
    point2D thispoint = basepoint + scaling * point2D( spectralLocus2degree[k].x , spectralLocus2degree[k].y );
    commands << thispoint << " l\n";
  }
  // close and stroke the shape
  commands << "s\n";

  // labels for spectral locus
  commands << "0.5 0.5 0 0 k\n";
  const float labelSize = 9.0f;
  const int wavelengthOffset = spectralLocus2degree[0].wavelength;
  for (auto &nm : locusLabelWavelengths ) {
    TextAlignment align;
    point2D offset = spectrumLabelOffset( nm,labelSize, align );
    size_t index = nm - wavelengthOffset;
    point2D thispoint = basepoint + scaling * point2D( spectralLocus2degree[index].x,
                                                       spectralLocus2degree[index].y );
    std::string number = std::to_string(nm);
    commands << AddGraphLabels( thispoint + offset, false, point2D(0,0), labelSize, number, align );
  }

  // plankian white curve
  commands << "0 0.25 0.25 0 K\n";
  const float start_temp = 1500.0f;   // degrees Kelvin
  const float end_temp = 20000.0f;
  const float temp_step = 200.0f;

  // scan over the planck curve and plot the lines
  XYColor firstXY = approx_planck( start_temp );
  firstPoint = basepoint + scaling * point2D( firstXY.x, firstXY.y );
  commands << firstPoint << " m\n";
  for (float temp = start_temp+temp_step; temp <= end_temp; temp += temp_step ) {
    XYColor thisXY = approx_planck( temp );
    point2D thispoint = basepoint + scaling * point2D( thisXY.x, thisXY.y );
    commands << thispoint << " l\n";
  }
  // stroke the curve
  commands << "S\n";

  // grestore
  commands << "Q\n";
  std::string commandString = commands.str();
  pdfout.AddXObject( bounds, commandString, "xyPlot" );
}

/******************************************************************************/

static
std::string plotCirclePDF( const point2D &center, float radius )
{
  std::ostringstream commands;

  const float handle_factor = float(4.0 * (M_SQRT2 - 1.0) / 3.0);
  const float K = radius * handle_factor;
  const point2D rx(radius,0);
  const point2D kx(K,0);
  const point2D ry(0,radius);
  const point2D ky(0,K);

  commands << center+rx << " m\n";
  commands << center+rx-ky << " " << center+kx-ry << " " << center-ry << " c\n";
  commands << center-kx-ry << " " << center-rx-ky << " " << center-rx << " c\n";
  commands << center-rx+ky << " " << center-kx+ry << " " << center+ry << " c\n";
  commands << center+kx+ry << " " << center+rx+ky << " " << center+rx << " c s\n";

  return commands.str();
}

/******************************************************************************/

// DEFERRED - full 128+ range is probably excessive for real world use
// what is an appropriate limit?        So far 130 looks fine.
// Fixed layout constant (not profile-derived): the a*/b* chart spans ±130, so
// the full extent is 260. Used as a divisor below; it is a non-zero
// compile-time constant, so those divisions can never divide by zero.
const float abChartScale = 2 * 130.0f;

static
void CreateABPlotXobject( PDFWriter &pdfout )
{
  std::ostringstream commands;
  float margin = 0.25f*inch2point;

  const float coarseIncrement = 10.0f;

  const float bottom = 0.0f;
  const float left = 0.0f;
  const float top = pdfout.PageHeight();
  const float right = pdfout.PageWidth();
  const Rect2D bounds ( left, right, bottom, top );
  const point2D basepoint( left+margin, bottom+margin );
  const point2D rangeX( right-left-2*margin, 0 );
  const point2D rangeY( 0, top-bottom-2*margin );
  const point2D center = 0.5f * (basepoint + point2D(right-margin,top-margin));
  const float maxRadius = std::max( right-left-2*margin, top-bottom-2*margin );


  // draw grid
  commands << "q\n";

  // clip to chart area
  commands << basepoint << " m " << (basepoint+rangeY) << " l\n";
  commands << (basepoint+rangeY+rangeX) << " l\n";
  commands << (basepoint+rangeX) << " l h W n\n";

  // vertical grid
  commands << "0.1 0 0 0 K\n";
  const point2D centerX(center.x,bottom+margin);
  for (float i = coarseIncrement; i <= abChartScale; i += coarseIncrement) {
    point2D startN = centerX + i/abChartScale * rangeX;
    commands << startN << " m " << (startN+rangeY) << " l S\n";
    point2D start2 = centerX - i/abChartScale * rangeX;
    commands << start2 << " m " << (start2+rangeY) << " l S\n";
  }
  // horizontal grid
  const point2D centerY(left+margin,center.y);
  for (float i = coarseIncrement; i <= abChartScale; i += coarseIncrement) {
    point2D startN = centerY + i/abChartScale * rangeY;
    commands << startN << " m " << (startN+rangeX) << " l S\n";
    point2D start2 = centerY - i/abChartScale * rangeY;
    commands << start2 << " m " << (start2+rangeX) << " l S\n";
  }

  // constant chroma circles are helpful
  const float chromaIncrement = 30.0f;
  const float chromaMax = 150.0f;
  for (float i = chromaIncrement; i <= chromaMax; i += chromaIncrement) {
    commands << plotCirclePDF( center, i*maxRadius/abChartScale );
  }

  // axes
  commands << "0.4 0 0 0 K\n";
  commands << centerX << " m " << (centerX+rangeY) << " l S\n";
  commands << centerY << " m " << (centerY+rangeX) << " l S\n";

// axes labels
  commands << "0.4 0 0 0 k\n";
  float labelSize = 10.0f;
  point2D labelPtYellow(center.x,top-margin);
  commands << AddGraphLabels( labelPtYellow, false, point2D(0,0), labelSize, "+b Yellow", kTextAlignCenter );
  point2D labelPtBlue( center.x,bottom+margin+labelSize*1.2f);
  commands << AddGraphLabels( labelPtBlue, false, point2D(0,0), labelSize, "-b Blue", kTextAlignCenter );
  point2D labelPtMagenta(right-margin,center.y);
  commands << AddGraphLabels( labelPtMagenta, false, point2D(0,0), labelSize, "+a Magenta", kTextAlignRight );
  point2D labelPtTeal(left+margin,center.y);
  commands << AddGraphLabels( labelPtTeal, false, point2D(0,0), labelSize, "-a Green", kTextAlignLeft );

  // end colored grid, grestore, gsave
  commands << "Q q\n";

  // grestore
  commands << "Q\n";
  std::string commandString = commands.str();
  pdfout.AddXObject( bounds, commandString, "abPlot" );
}

/******************************************************************************/

static
XYColor xyFromICCXYZFloat( const icFloatNumber *xyz )
{
  float X = xyz[0];
  float Y = xyz[1];
  float Z = xyz[2];

  float sum = X + Y + Z;
  if (sum <= 1e-8)
    return XYColor(0,0);

  float x = X / sum;
  float y = Y / sum;
  return XYColor(x,y);
}

/******************************************************************************/

static
std::string plotSquarePDF( const point2D &center, float size )
{
  std::ostringstream commands;

  float half = 0.5f * size;

  point2D pt0(center.x-half,center.y-half);
  point2D pt1(center.x-half,center.y+half);
  point2D pt2(center.x+half,center.y+half);
  point2D pt3(center.x+half,center.y-half);

  commands << pt0 << " m " << pt1 << " l\n";
  commands << pt2 << " l\n";
  commands << pt3 << " l s\n";

  return commands.str();
}

/******************************************************************************/

#if USE_SVG
static
void graph1DLUTSVG( CIccCurve *curve, const std::string &name,
        const std::string &description, SVGOut &svgfile, int steps )
{
  svgfile.NextPage();
  svgfile.StartGroup( name );

  // draw title/description
  std::string font = "Arial";
  std::string style = "Bold";
  std::string align = "Center";

  std::string clean_description( description );
  // remove any line breaks from our text, because SVG doesn't do line breaks
  std::replace( clean_description.begin(), clean_description.end(), '\n', ' ');
  // and wrap our text in CDATA, because SVG doesn't like < > &
  std::string outdescription = "<![CDATA[" + name + " " + clean_description + "]]>";
  svgfile.AddText( 8*0.5*inch2mm, 0.25f*inch2mm, outdescription, 14.0f, font, style, align );

  // draw axes
  point2D basepoint( 0.5f*inch2mm, 7.5f*inch2mm );
  point2D rangeX( 7.0f*inch2mm, 0.0f );
  point2D tickLengthX( 0, 5 );
  DrawAxisSVG( svgfile, basepoint, rangeX, tickLengthX, "Input" );

  point2D rangeY( 0.0, -7.0*inch2mm );
  point2D tickLengthY( -5, 0 );
  DrawAxisSVG( svgfile, basepoint, rangeY, tickLengthY, "Output" );

  // draw the curve
  pointList points(steps+1);
  float scale = (7.5f-0.5f)*inch2mm;
  point2D base( 0.5f*inch2mm, 7.5f*inch2mm );
  for (int i = 0; i <= steps; ++i ) {
    float input = i / (float)steps;
    float output = curve->Apply( input );
    if (std::isnan(output)) output = 0.0;
    if (std::isinf(output)) output = 1.0;
    if (output > 1.0f) output = 1.0f;
    if (output < 0.0f) output = 0.0f;
    points[i] = point2D( input*scale, -output*scale ) + base;
  }
  svgfile.AddPolyLine( points, false, false );

  svgfile.EndGroup();
}
#endif  // USE_SVG

/******************************************************************************/

static
std::vector<std::string> splitTextLines(const std::string& str)
{
  const char newline = '\n';
  std::vector<std::string> lines;
  size_t start = 0;
  size_t end = str.find(newline);
  while (end != std::string::npos) {
    lines.push_back(str.substr(start, end - start));
    start = end + 1;
    end = str.find(newline, start);
  }
  auto temp = str.substr(start);
  if (temp.size() > 0)
    lines.push_back(temp);
  return lines;
}

/******************************************************************************/

#if 0
// output graphic representation of response curve 1D LUTs
//     or would, if I could find any example of profiles using response curves...
// return number of output items created
static
int outputResponseCurves(CIccProfile * /* pIcc */, CIccTag *tag, const std::string &sigDesc,
                        PDFWriter &pdffile, const std::string &filename )
{
  const size_t bufSize = 64;
  char buf[bufSize];

  if (!tag) {
    fprintf(stderr, "%s: ERROR - missing data for %s\n", icSanitizeConsoleText(filename.c_str()).c_str(), icSanitizeConsoleText(sigDesc.c_str()).c_str());
    return 0;
  }

  icTagTypeSignature typeSig = tag->GetType();
  if (typeSig != icSigResponseCurveSet16Type)  {
    fprintf(stderr,"%s: Unknown ResponseCurve type %s for tag %s\n",
         icSanitizeConsoleText(filename.c_str()).c_str(), icGetSig(buf, bufSize, typeSig),
         icSanitizeConsoleText(sigDesc.c_str()).c_str() );
    return 0;
  }

  CIccTagResponseCurveSet16 *curves = dynamic_cast<CIccTagResponseCurveSet16*> (tag);
  if (!curves) {
      fprintf(stderr, "%s: Skipping %s: unable to convert response curves\n", icSanitizeConsoleText(filename.c_str()).c_str(), icSanitizeConsoleText(sigDesc.c_str()).c_str());
      return 0;
  }

  //icUInt16Number channels = curves->GetNumChannels();
  CIccResponseCurveStruct *curveIter = curves->GetFirstCurves();
  while (curveIter != NULL) {

// TODO - read and output

    curveIter = curves->GetNextCurves();
  }


  return 0; // no output created

}   // end outputResponseCurves()
#endif

/******************************************************************************/

struct namedLAB {
    namedLAB() : L(0), a(0), b(0) {}

    namedLAB( std::string nn, float LL, float aa, float bb ) :
        name(nn), L(LL), a(aa), b(bb) {}

    std::string name;
    float L, a, b;
};

typedef std::vector<namedLAB> namedLabList;

/******************************************************************************/

static
int graphNamedColorsXYPDF( namedLabList &colorsOut, const std::string &description,
                        icFloatNumber *XYZIlluminant, PDFWriter &pdffile )
{
  std::ostringstream commands;

  const float bottom = 0.0f;
  const float left = 0.0f;
  const float top = pdffile.PageHeight();
  const float right = pdffile.PageWidth();
  Rect2D bounds ( left, right, bottom, top );
  const float margin = 0.25f*inch2point;
  const point2D basepoint( left+margin, bottom+margin );
  const point2D rangeX( right-left-2*margin, 0 );
  const point2D rangeY( 0, top-bottom-2*margin );
  point2D scaling = (rangeX + rangeY) / chromaticityChartScale;
  float markSize = 4.0f;
  float textSize = 10.0f;

  // plot on AB grid
  // if the xyPlot xobject doesn't exist, create it now
  if (!pdffile.xobjectExists("xyPlot"))
    CreateXYPlotXobject( pdffile );

  // add the common axes
  commands << "/xyPlot Do\n";

  // add label
  point2D range( right - left, 0 );
  point2D labelBase( left, top );
  point2D tickLength(0,0);
  commands << AddGraphLabels( labelBase + range*0.5, false, tickLength, 12, description );

  point2D labelOffset( 0, markSize + 2 + textSize );
  for (auto &sample : colorsOut) {
    icFloatNumber icLAB[3];
    icFloatNumber xyzOut[3];
    icLAB[0] = sample.L;
    icLAB[1] = sample.a;
    icLAB[2] = sample.b;
    icLabtoXYZ( xyzOut, icLAB, XYZIlluminant );
    XYColor theXY = xyFromICCXYZFloat( xyzOut );

    point2D plotCenter = basepoint + scaling * point2D( theXY.x, theXY.y );
    commands << plotSquarePDF( plotCenter, markSize);
    commands << AddGraphLabels( plotCenter+labelOffset, false, point2D(0,0),
                                textSize, sample.name, kTextAlignLeft );
  }

  // and finally create the graphics object and page
  PDFGraphic *graphics = new PDFGraphic( commands.str() );
  pdffile.AddObject( graphics );
  size_t content = pdffile.ObjectCount();

  pdffile.AddPage( content, "xyPlot" );

  return 1;
}

/******************************************************************************/

static
int graphNamedColorsABPDF( namedLabList &colorsOut, const std::string &description,
                        icFloatNumber * /*XYZIlluminant*/, PDFWriter &pdffile )
{
  std::ostringstream commands;

  const float bottom = 0.0f;
  const float left = 0.0f;
  const float top = pdffile.PageHeight();
  const float right = pdffile.PageWidth();
  Rect2D bounds ( left, right, bottom, top );
  const float margin = 0.25*inch2point;
  const point2D basepoint( left+margin, bottom+margin );
  const point2D rangeX( right-left-2*margin, 0 );
  const point2D rangeY( 0, top-bottom-2*margin );
  const point2D center = 0.5f * (basepoint + point2D(right-margin,top-margin));
  float maxRadius = std::max( right-left-2*margin, top-bottom-2*margin );

  // plot on AB grid
  // if the abPlot xobject doesn't exist, create it now
  if (!pdffile.xobjectExists("abPlot"))
    CreateABPlotXobject( pdffile );

  // add the common axes
  commands << "/abPlot Do\n";

  // add label
  point2D range( right - left, 0 );
  point2D labelBase( left, top );
  point2D tickLength(0,0);
  commands << AddGraphLabels( labelBase + range*0.5, false, tickLength, 12, description );


  float symbolSize = 4.0f;
  float labelSize = 10.0f;
  point2D labelOffset( 0, symbolSize + 2 + labelSize );
  for (auto &sample : colorsOut) {
    point2D colorPt( sample.a*maxRadius/abChartScale, sample.b*maxRadius/abChartScale );
    point2D plotCenter = center + colorPt;
    commands << plotSquarePDF( plotCenter, symbolSize);
    commands << AddGraphLabels( plotCenter+labelOffset, false, point2D(0,0),
                                labelSize, sample.name, kTextAlignLeft );
  }


  // and finally create the graphics object and page
  PDFGraphic *graphics = new PDFGraphic( commands.str() );
  pdffile.AddObject( graphics );
  size_t content = pdffile.ObjectCount();

  pdffile.AddPage( content, "abPlot" );

  return 1;
}

/******************************************************************************/

static
int graphNamedColorsPDF( namedLabList &colorsOut, const std::string &description,
                        icFloatNumber *XYZIlluminant, PDFWriter &pdffile )
{
  std::ostringstream commands;
  int outputObjects = 0;

  outputObjects += graphNamedColorsABPDF( colorsOut, description, XYZIlluminant, pdffile );

  outputObjects += graphNamedColorsXYPDF( colorsOut, description, XYZIlluminant, pdffile );

// TODO - CIECAM16 plot as well?
    //#include "IccCAM.h" -- is CIECAM02
    // would have to add CAM16 code

  return outputObjects;
}

/******************************************************************************/

static
std::string remove_extension( const std::string& filename)
{
  size_t lastdot = filename.find_last_of(".");
  if (lastdot == std::string::npos || lastdot == 0) {
    return filename;
  }
  return filename.substr(0, lastdot);
}

/******************************************************************************/

// -- IccViz-backed rendering --------------------------------------------------
//
// The functions below replace the inline profile-data extraction that the
// original output1DLUT / output3DLUT / outputNamedColors / graphChromaticityPDF
// performed by walking tags themselves. Instead they consume the DATA that
// IccVizModel (iccviz::RenderGraph / RenderRaster) returns  -  2-D point series
// and ICC-normalized raster samples  -  and feed it through the SAME MiniPDF /
// MiniTIFF drawing primitives the original used. The artifacts look the same;
// only the data source moved behind the iccviz API.

// find a series by id within an iccviz graph (NULL if absent)
static
const iccviz::Series *findSeries( const iccviz::Graph &graph, const std::string &id )
{
  for (const auto &s : graph.series)
    if (s.id == id)
      return &s;
  return NULL;
}

/******************************************************************************/

// plot RGB chromaticities + white point from an iccviz ChromaticityXY graph.
// (replaces graphChromaticityPDF, which read the colorant/whitepoint tags itself)
static
int renderChromaticityGraph( const iccviz::Graph &graph, PDFWriter &pdffile )
{
  std::ostringstream commands;

  float bottom = 0.0f;
  float left = 0.0f;
  float top = pdffile.PageHeight();
  float right = pdffile.PageWidth();
  Rect2D bounds ( left, right, bottom, top );
  float margin = 0.25f*inch2point;

  // if the xyPlot xobject doesn't exist, create it now
  if (!pdffile.xobjectExists("xyPlot"))
    CreateXYPlotXobject( pdffile );

  // add the common axes
  commands << "/xyPlot Do\n";

  // add label
  point2D range( right - left, 0 );
  point2D labelBase( left, top );
  point2D tickLength(0,0);
  commands << AddGraphLabels( labelBase + range*0.5, false, tickLength, 12.0f, "Chromaticity xy" );

  // gsave, color black
  commands << "q 0 0 0 1 K\n";

  point2D basepoint( left+margin, bottom+margin );
  point2D rangeX( right-bottom-2*margin, 0 );
  point2D rangeY( 0, top-bottom-2*margin );
  point2D scaling = (rangeX + rangeY) / chromaticityChartScale;
  float markSize = 4.0f;
  float textSize = 10.0f;

  // the "primaries" series carries White (if present) then R/G/B as (x,y)
  const iccviz::Series *prim = findSeries( graph, "primaries" );
  if (prim) {
    point2D labelOffset( 0, markSize+2+textSize );
    for (const auto &v : prim->verts) {
      point2D thePt = basepoint + scaling * point2D( v.x, v.y );
      commands << plotSquarePDF( thePt, markSize );
      commands << AddGraphLabels( thePt + labelOffset, false, point2D(0,0),
                                  textSize, v.label, kTextAlignLeft );
    }
  }

  // the "gamut" series is the R-G-B triangle outline
  const iccviz::Series *gamut = findSeries( graph, "gamut" );
  if (gamut && gamut->verts.size() >= 3) {
    point2D redPt   = basepoint + scaling * point2D( gamut->verts[0].x, gamut->verts[0].y );
    point2D greenPt = basepoint + scaling * point2D( gamut->verts[1].x, gamut->verts[1].y );
    point2D bluePt  = basepoint + scaling * point2D( gamut->verts[2].x, gamut->verts[2].y );
    // draw lines between points for gamut
    commands << "0 0 0 0.5 K\n";
    commands << redPt << " m " << greenPt << " l\n";
    commands << bluePt << " l s\n";
  }

  // grestore
  commands << "Q\n";

  // and finally create the graphics object and page
  PDFGraphic *graphics = new PDFGraphic( commands.str() );
  pdffile.AddObject( graphics );
  size_t content = pdffile.ObjectCount();

  pdffile.AddPage( content, "xyPlot" );

  return 1;
}

/******************************************************************************/

// draw a 1-D tone curve from an iccviz Curve1D graph.
// (replaces graph1DLUTPDF, which sampled curve->Apply itself; the iccviz "curve"
// series is already sampled, clipped to [0,1] and identity-optimized)
static
int renderCurveGraph( const iccviz::Graph &graph, PDFWriter &pdffile )
{
  std::ostringstream commands;

  float bottom = 0.0f;
  float left = 0.0f;
  float top = pdffile.PageHeight();
  float right = pdffile.PageWidth();
  Rect2D bounds ( left, right, bottom, top );

  // if the axes xobject doesn't exist, create it now
  if (!pdffile.xobjectExists("Axes"))
    CreateAxesXobject( pdffile );

  // add the common axes
  commands << "/Axes Do\n";

  // label (may be a couple of lines) - the curve name then its description
  const std::string &name = graph.title;
  std::vector<std::string> lines = splitTextLines( graph.description );
  float labelSize = 12.0f;     // points
  float leading = labelSize * 1.1f;
  float indent = 0.5f * inch2point;
  commands << "BT /F1 " << labelSize << " Tf ";
  size_t line_num = 0;
  for (size_t i = 0; i < lines.size(); ++i, ++line_num) {
    std::string label = lines[i];
    if (label.size() == 0)  // double returns are not pretty
        continue;
    if (line_num == 0) {
      label = name + " " + label;
      float textHalf = labelSize * 0.3f * label.size();
      point2D labelPt( 0.5f*right - textHalf, top - 0.2f*inch2point );
      commands << labelPt << " Td ";
    }
    else {
      commands << " " << indent << " " << -leading << " Td ";
      indent = 0.0f;
    }
    commands << "(" << icPdfEscape(label) << ") Tj\n";
  }
  commands << "ET\n";

  // draw the curve from the iccviz "curve" series
  const iccviz::Series *curve = findSeries( graph, "curve" );
  float scale = (7.5f-0.5f)*inch2point;
  const point2D base( 0.5f*inch2point, 0.5f*inch2point );
  if (curve && !curve->verts.empty()) {
      commands << base << " m\n";
      for (const auto &v : curve->verts) {
        point2D currentPt( v.x*scale, v.y*scale );
        commands << (base+currentPt) << " l\n";
      }
      commands << "S\n";
  }

  // and finally create the graphics object and page
  PDFGraphic *graphics = new PDFGraphic( commands.str() );
  pdffile.AddObject( graphics );
  size_t content = pdffile.ObjectCount();

  pdffile.AddPage( content, "Axes" );

  return 1;
}

/******************************************************************************/

// draw the neutral-axis (GCR / ink-build) graph from an iccviz NeutralAxisInking
// graph. Unlike renderCurveGraph (a single normalized "curve" series), this graph
// carries one Primary series per device colorant: Vertex.x is L* (100 at white,
// falling to 0 at black) and Vertex.y is that colorant's amount in percent. We
// plot every colorant's ink-build polyline together on one L* vs %-ink chart,
// each in a distinct stroke colour, with a channel-name legend, so the page shows
// how much of each ink the B2A (PCS->device) table lays down along the neutral
// (a*=b*=0) axis.
static
int renderNeutralAxisGraph( const iccviz::Graph &graph, PDFWriter &pdffile )
{
  std::ostringstream commands;

  const float margin = 0.5f*inch2point;
  const float top = pdffile.PageHeight();
  const float right = pdffile.PageWidth();

  // shared L*/%-ink axes frame (created lazily, like "Axes"/"xyPlot")
  if (!pdffile.xobjectExists("NeutralAxes"))
    CreateNeutralAxesXobject( pdffile );
  commands << "/NeutralAxes Do\n";

  // plot origin + span: the drawable area inside the axis margins. Matches the
  // geometry CreateNeutralAxesXobject drew, so the data aligns with the ticks.
  const point2D base( margin, margin );
  const float scaleX = right - 2*margin;
  const float scaleY = top - 2*margin;

  // centred title along the top
  commands << AddGraphLabels( point2D( 0.5f*right, top - 0.2f*inch2point ),
                              false, point2D(0,0), 12.0f, graph.title );

  // One distinct CMYK stroke colour per colorant, indexed by channel. Sized to the
  // maximum device channel count (kMaxInkChannels = 15) so every ink in an N-colour
  // profile draws with its own colour in the plot and legend instead of wrapping and
  // aliasing at 8 (channels 9..15 previously repeated cyan, magenta, ...).
  static const char* const kInkStroke[] = {
    "1 0 0 0 K",      // cyan
    "0 1 0 0 K",      // magenta
    "0 0 1 0 K",      // yellow
    "0 0 0 1 K",      // black
    "0 0.55 1 0 K",   // orange
    "1 0 1 0 K",      // green
    "0.9 0.6 0 0 K",  // blue
    "0 0 0 0.55 K",   // grey
    "0 1 1 0 K",      // red
    "0.5 0.85 0 0 K", // violet
    "0.7 0 0.4 0 K",  // teal
    "0 0.5 0.7 0.3 K",// brown
    "0.4 0 1 0 K",    // lime
    "0 0.5 0.25 0 K", // pink
    "0 0 0 0.8 K",    // dark grey
  };
  static const size_t kInkStrokeCount = sizeof(kInkStroke) / sizeof(kInkStroke[0]);

  commands << "q\n";

  // each colorant's ink-build polyline: L* 100 maps to the left edge, 0 to the
  // right; % ink 0..100 maps bottom to top. Clamp to the plot box defensively so
  // an out-of-range sample (untrusted profile data) can't draw outside the axes.
  for (size_t c = 0; c < graph.series.size(); ++c) {
    const iccviz::Series &s = graph.series[c];
    if (s.verts.empty())
      continue;
    commands << kInkStroke[c % kInkStrokeCount] << "\n";
    bool first = true;
    for (const auto &v : s.verts) {
      float sx = (100.0f - v.x) / 100.0f;   // L* 100 (left) .. 0 (right)
      float sy = v.y / 100.0f;              // 0 .. 100% ink
      if (sx < 0.0f) sx = 0.0f; else if (sx > 1.0f) sx = 1.0f;
      if (sy < 0.0f) sy = 0.0f; else if (sy > 1.0f) sy = 1.0f;
      point2D p( base.x + sx*scaleX, base.y + sy*scaleY );
      commands << p << (first ? " m\n" : " l\n");
      first = false;
    }
    commands << "S\n";
  }

  // legend: a short colour swatch line + channel name per colorant, top-right.
  const float legendX = base.x + scaleX - 1.6f*inch2point;
  const float legendTop = base.y + scaleY - 0.2f*inch2point;
  for (size_t c = 0; c < graph.series.size(); ++c) {
    const float ly = legendTop - static_cast<float>(c) * 14.0f;
    commands << kInkStroke[c % kInkStrokeCount] << "\n";
    point2D a( legendX, ly ), b( legendX + 18.0f, ly );
    commands << a << " m " << b << " l S\n";
    commands << AddGraphLabels( point2D( legendX + 22.0f, ly + 4.0f ),
                                false, point2D(0,0), 10.0f, graph.series[c].name,
                                kTextAlignLeft );
  }

  commands << "Q\n";

  PDFGraphic *graphics = new PDFGraphic( commands.str() );
  pdffile.AddObject( graphics );
  size_t content = pdffile.ObjectCount();

  pdffile.AddPage( content, "NeutralAxes" );

  return 1;
}

/******************************************************************************/

// output graphic representation of 1D and nD LUTs
static
int processLuts(CIccProfile *pIcc, const char *profilePath )
{
  int outputItems = 0;
  // Counted separately from outputItems purely so the success line below can name
  // how many rasters actually reached disk. outputItems is deliberately left alone:
  // it is the pre-existing signal main() turns into the process exit code (#1550),
  // and narrowing it to "writes that succeeded" would change that contract.
  int tiffsWritten = 0;

  std::string tmpName = remove_extension( profilePath );
  std::string basename = icSanitizeFileName( tmpName );

// write next to input file
// write output to basename + _luts.pdf
// write basename + _ + tag + .tiff for nD LUTs

  std::string pdfPath = basename + "_luts.pdf";
  PDFWriter pdffile( pdfPath, 8*inch2point, 8*inch2point );

  // illuminant for the named-colour xy projection (Lab -> XYZ -> xy)
  icFloatNumber illum[3];
  pIcc->getNormIlluminantXYZ( illum );

  // Drive everything from the data-first IccVizModel API: enumerate the
  // visualizations the profile supports, render each one's DATA, then draw it
  // with the Mini* writers. The original walked pIcc->m_Tags and extracted the
  // data inline; that work now lives behind iccviz::Enumerate / Render*.
  // Enumerate now returns a single deterministic order built from a fixed canonical
  // signature list (NOT the profile's tag-table order; the Order::TagTable parameter
  // was retired upstream), so no ordering argument is passed.
  std::vector<iccviz::Descriptor> descriptors =
      iccviz::Enumerate( pIcc );

  for (const auto &d : descriptors) {

    // nD CLUT lattice -> TIFF (replaces output3DLUT's raster path)
    if (d.output == iccviz::Output::Raster) {
      iccviz::RasterResult res = iccviz::RenderRaster( pIcc, d.id );
      if (!res.ok)
        continue;
      std::string sigDesc = d.id.substr( std::string("clut:").size() );
      std::string tiffPath = basename + "_" + sigDesc + ".tif";
      // Raster.photometric already carries the TIFF_MODE_* value the original
      // computed via TIFFColorModelFromICCModel(outputSpace).
      if (!WriteTIFF( tiffPath.c_str(), 100, res.raster.photometric,
                      res.raster.samples.data(),
                      res.raster.width, res.raster.height,
                      res.raster.channels, res.raster.bitsPerChannel )) {
        fprintf(stderr, "%s: Failed to write TIFF: %s\n", icSanitizeConsoleText(basename.c_str()).c_str(), icSanitizeConsoleText(tiffPath.c_str()).c_str());
      }
      else {
        ++tiffsWritten;
      }
      ++outputItems;
      continue;
    }

    // graph kinds
    switch (d.kind) {

      // RGB chromaticities + white point (was graphChromaticityPDF)
      case iccviz::Kind::ChromaticityXY:
        {
        iccviz::GraphResult res = iccviz::RenderGraph( pIcc, d.id );
        if (res.ok)
          outputItems += renderChromaticityGraph( res.graph, pdffile );
        }
        break;

      // 1D TRC / LUT A,B,M curves (was output1DLUT)
      case iccviz::Kind::Curve1D:
        {
        iccviz::GraphResult res = iccviz::RenderGraph( pIcc, d.id );
        if (res.ok)
          outputItems += renderCurveGraph( res.graph, pdffile );
        }
        break;

      // named / colorant colours (was outputNamedColors). The a*b* render
      // carries the Lab colours; build the legacy list once and emit BOTH the
      // a*b* and xy pages, exactly as graphNamedColorsPDF did. The matching
      // NamedColorsXY descriptor is therefore handled here and skipped below.
      case iccviz::Kind::NamedColorsAB:
        {
        iccviz::GraphResult res = iccviz::RenderGraph( pIcc, d.id );
        if (res.ok) {
          const iccviz::Series *colors = findSeries( res.graph, "colors" );
          if (colors) {
            namedLabList colorsOut;
            for (const auto &v : colors->verts)   // x=a*, y=b*, aux=L*, label=name
              colorsOut.push_back( namedLAB( v.label, v.aux, v.x, v.y ) );
            // recover the original "<table>: <sig>" page label from the base
            // title (graph title is "<table>  -  a*b*"): Colorant Table / Named
            // Color Table / Color Array (v5 tagArray).
            std::string table = "Named Color Table";
            if (res.graph.title.rfind("Colorant Table", 0) == 0)   table = "Colorant Table";
            else if (res.graph.title.rfind("Color Array", 0) == 0) table = "Color Array";
            std::string sigDesc = d.id.substr( std::string("named:ab:").size() );
            outputItems += graphNamedColorsPDF( colorsOut, table + ": " + sigDesc,
                                                illum, pdffile );
          }
        }
        }
        break;

      // emitted together with its NamedColorsAB partner above
      case iccviz::Kind::NamedColorsXY:
        break;

      // neutral-axis ink-build curve (one B2A / PCS->device table per page)
      case iccviz::Kind::NeutralAxisInking:
        {
        iccviz::GraphResult res = iccviz::RenderGraph( pIcc, d.id );
        if (res.ok)
          outputItems += renderNeutralAxisGraph( res.graph, pdffile );
        }
        break;

// Future visualizations (carried over from iccProfileVisualize's intent list).
// In this data-first port they are added by extending iccviz::Enumerate / the
// IccVizModel producers rather than this switch  -  the tool just draws whatever
// the model enumerates.
// TODO - plot gamut from A2B and B2A tags into xy and LAB plots
//        (ongoing iccProfileVisualize gamut work; the convex_hull2D / cross()
//         helpers above are reserved for hulling the projected CLUT samples)
// TODO - plot named spectra as graphs?
// TODO - response curves (responseCurveSet16; cf. the disabled
//        outputResponseCurves below  -  no profile using them found yet)
// TODO - embedded height image
// TODO - embedded normal image
// TODO - BRDF images?
// TODO - LUT content from MPE tags?
// TODO - spectral viewing conditions?
// TODO - all XYZ type tags?
// TODO - curveSetElement
// TODO - singleSampledCurve
// TODO - segmentedCurve

      // ignore everything else
      default:
        break;

    }   // end switch over descriptor kind
  }   // end loop over descriptors

  pdffile.CloseFile();

  // Confirm success on stdout. Until now the tool printed NOTHING on a successful
  // run - every message in this file is an error on stderr - so a user had no
  // indication that anything had been produced and had to go stat the output
  // directory to tell a working run from a silent no-op (#1777 QA feedback). The
  // line names the artefacts rather than printing a bare "Ok" so that it is useful
  // when several profiles are processed in one invocation, and it goes to stdout so
  // that redirecting diagnostics does not also swallow the confirmation. Nothing is
  // printed when outputItems == 0: main() already reports that case as a failure on
  // stderr and exits nonzero, and a "wrote nothing" success line would contradict it.
  if (outputItems > 0) {
    printf("%s: wrote %s", icSanitizeConsoleText(basename.c_str()).c_str(), icSanitizeConsoleText(pdfPath.c_str()).c_str());
    if (tiffsWritten > 0)
      printf(" and %d TIFF raster(s)", tiffsWritten);
    printf("\n");
  }

  return outputItems;

}   // end processLuts()

/******************************************************************************/

static
void printUsage(void)
{
  printf("Usage: iccProfileVisualize input_profiles\n");
  printf("  output will be TIFF and PDF files next to each input profile.\n");
  printf("iccProfileVisualize built with IccProfLib version " ICCPROFLIBVER "\n\n");
}

/******************************************************************************/

int main(int argc, char* argv[])
{
#if defined(MEMORY_LEAK_CHECK) && defined(_DEBUG)
#if defined(WIN32) || defined(_WIN32)
#if 0
  // Suppress windows dialogs for assertions and errors - send to stderr instead during batch CLI processing
  _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
  _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
  _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
  _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
  int tmp = _CrtSetDbgFlag(_CRTDBG_REPORT_FLAG);
  tmp = tmp | _CRTDBG_LEAK_CHECK_DF | _CRTDBG_ALLOC_MEM_DF; // | _CRTDBG_CHECK_ALWAYS_DF;
  _CrtSetDbgFlag(tmp);
  //_CrtSetBreakAlloc(1163);
#elif __GLIBC__
  mcheck(NULL);
#endif // WIN32
#endif // MEMORY_LEAK_CHECK && _DEBUG

  if (argc <= 1 || !strcmp(argv[1], "-h") || !strcmp(argv[1], "--help")) {
    printUsage();
    return 0;
  }

// if we need options in the future, then parse -* and add all unknowns to a list of filenames

  // Track per-file outcome so the process exit code reflects real success.
  // The upstream reference tool returns 0 unconditionally, which makes scripts
  // and CI treat an unparseable profile (or one that yields no output) as a
  // success. We diverge deliberately here (PR #1517 QA Finding 1, #1550): any
  // input that fails to parse, throws, or produces no requested output marks
  // the run as failed and yields a nonzero exit.
  int status = 0;

  for (int k = 1; k < argc; ++k) {
    try {
      CIccProfile *pIcc = OpenIccProfile( argv[k] );
      if (!pIcc) {
        fprintf(stderr,"Unable to parse '%s' as ICC profile!\n", icSanitizeConsoleText(argv[k]).c_str());
        status = -1;
        continue;
      }

      // DEBUGGING printf("Processing profile '%s'\n", argv[k]);
      auto count = processLuts( pIcc, argv[k] );
      if (!count) {
        fprintf(stderr,"Profile %s had no content for output\n", icSanitizeConsoleText(argv[k]).c_str() );
        status = -1;
      }

      delete pIcc;
    }   // end try
    catch (const std::exception& e) {
      fprintf(stderr, "%s: ERROR exception: '%s'\n", icSanitizeConsoleText(argv[k]).c_str(), icSanitizeConsoleText(e.what()).c_str() );
      status = -1;
    }
    catch (...) {
      fprintf(stderr, "%s: ERROR: unknown exception\n", icSanitizeConsoleText(argv[k]).c_str() );
      status = -1;
    }

  } // end for argc

  return status;
}

/******************************************************************************/
