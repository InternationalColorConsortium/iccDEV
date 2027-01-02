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
#include "IccSparseMatrix.h"

#include <cstring>
#include <new>

CIccSparseMatrix::CIccSparseMatrix(void *pMatrix, size_t nSize, icSparseMatrixType nType, bool bInitFromData/*=false*/)
{
  m_pMatrix = (unsigned char*)pMatrix;
  m_nRawSize = nSize;
  m_nType = nType;
  m_Data = NULL;

  // bInitFromData dereferences the first 4 bytes of pMatrix. Callers
  // inside IccProfLib guarantee at least 4 bytes, but this ctor is
  // public API — external callers might pass a short buffer.
  if (bInitFromData && pMatrix && nSize >= 2*sizeof(icUInt16Number)) {
    icUInt16Number nRows = *((icUInt16Number*)pMatrix);
    icUInt16Number nCols = *((icUInt16Number*)(m_pMatrix+sizeof(icUInt16Number)));
    Init(nRows, nCols);
  }
  else {
    m_nRows = 0;
    m_nCols = 0;
    m_nMaxEntries = 0;
    m_RowStart = NULL;
    m_ColumnIndices = NULL;
  }
}

CIccSparseMatrix::CIccSparseMatrix(const CIccSparseMatrix &mtx)
{
  m_pMatrix = mtx.m_pMatrix;
  m_nRawSize = mtx.m_nRawSize;
  m_nType = mtx.m_nType;
  m_Data = NULL;

  if (mtx.m_Data) {
    switch (m_nType) {
    case icSparseMatrixUInt8:
      m_Data = new (std::nothrow)CIccSparseMatrixUInt8();
      break;
    case icSparseMatrixUInt16:
      m_Data = new (std::nothrow)CIccSparseMatrixUInt16();
      break;
    case icSparseMatrixFloat16:
      m_Data = new (std::nothrow)CIccSparseMatrixFloat16();
      break;
    case icSparseMatrixFloat32:
      m_Data = new (std::nothrow)CIccSparseMatrixFloat32();
      break;
    case icSparseMatrixFloatNum:
      m_Data = new (std::nothrow)CIccSparseMatrixFloatNum();
      break;    // without this, we have a memory leak!
    default:
      m_Data = NULL;
    }
  }

  if (m_Data) {
    Init(mtx.m_nRows, mtx.m_nCols);  
  }
  else {
    m_nRows = 0;
    m_nCols = 0;
    m_nMaxEntries = 0;
    m_RowStart = NULL;
    m_ColumnIndices = NULL;
  }
}

CIccSparseMatrix::~CIccSparseMatrix(void)
{
  delete m_Data;
}

CIccSparseMatrix &CIccSparseMatrix::operator=(const CIccSparseMatrix &mtx)
{
  m_pMatrix = mtx.m_pMatrix;
  m_nRawSize = mtx.m_nRawSize;
  m_nType = mtx.m_nType;

  delete m_Data;
  m_Data = NULL;

  if (mtx.m_Data) {
    switch (m_nType) {
    case icSparseMatrixUInt8:
      m_Data = new (std::nothrow)CIccSparseMatrixUInt8();
      break;
    case icSparseMatrixUInt16:
      m_Data = new (std::nothrow)CIccSparseMatrixUInt16();
      break;
    case icSparseMatrixFloat16:
      m_Data = new (std::nothrow)CIccSparseMatrixFloat16();
      break;
    case icSparseMatrixFloat32:
      m_Data = new (std::nothrow)CIccSparseMatrixFloat32();
      break;
    case icSparseMatrixFloatNum:
      m_Data = new (std::nothrow)CIccSparseMatrixFloatNum();
      break;    // without this, we have a memory leak!
    default:
      m_Data = NULL;
    }
  }

  if (m_Data) {
    Init(mtx.m_nRows, mtx.m_nCols);  
  }
  else {
    m_nRows = 0;
    m_nCols = 0;
    m_nMaxEntries = 0;
  }

  return *this;
}

bool CIccSparseMatrix::Reset(void *pMatrix, size_t nSize, icSparseMatrixType nType, bool bInitFromData/*=true*/)
{
  delete m_Data;

  m_pMatrix = (unsigned char*)pMatrix;
  m_nRawSize = nSize;
  m_nType = nType;
  m_Data = NULL;

  // Same guard as the ctor: don't dereference short buffers.
  if (bInitFromData && pMatrix && nSize >= 2*sizeof(icUInt16Number)) {
    icUInt16Number nRows = *((icUInt16Number*)pMatrix);
    icUInt16Number nCols = *((icUInt16Number*)(m_pMatrix+sizeof(icUInt16Number)));
    return Init(nRows, nCols);
  }
  else {
    m_nRows = 0;
    m_nCols = 0;
    m_nMaxEntries = 0;
    m_RowStart = NULL;
    m_ColumnIndices = NULL;
    return true;
  }

}


bool CIccSparseMatrix::Init(icUInt16Number nRows, icUInt16Number nCols, bool bSetData/*=false*/)
{
  if (!m_pMatrix)
    return false;

  // Hard upper bound on profile-controlled dimensions to defend
  // Union()/iteration loops against malformed sparse matrix data
  // (CWE-400/CWE-834). Real ICC spectral matrices have ~36-95 rows
  // (visible-spectrum sampling); 4096 is a generous ceiling.
  const icUInt16Number kMaxSparseMatrixDim = 4096;
  if (nRows > kMaxSparseMatrixDim || nCols > kMaxSparseMatrixDim) {
    m_nRows = 0;
    m_nCols = 0;
    delete m_Data;
    m_Data = NULL;
    m_RowStart = NULL;
    m_ColumnIndices = NULL;
    m_nMaxEntries = 0;
    return false;
  }

  icUInt16Number *Dim = (icUInt16Number*)m_pMatrix;

  delete m_Data;
  m_Data = NULL;

  switch (m_nType) {
    case icSparseMatrixUInt8:
      m_Data = new (std::nothrow)CIccSparseMatrixUInt8();
      break;
    case icSparseMatrixUInt16:
      m_Data = new (std::nothrow)CIccSparseMatrixUInt16();
      break;
    case icSparseMatrixFloat16:
      m_Data = new (std::nothrow)CIccSparseMatrixFloat16();
      break;
    case icSparseMatrixFloat32:
      m_Data = new (std::nothrow)CIccSparseMatrixFloat32();
      break;
    case icSparseMatrixFloatNum:
      m_Data = new (std::nothrow)CIccSparseMatrixFloatNum();
      break;
    default:
      m_Data = NULL;
      break;
  }
  
  if (!m_Data) {
    m_nRows = 0;
    m_nCols = 0;
    if (bSetData) {
      Dim[0] = 0;
      Dim[1] = 0;
    }
    m_RowStart = NULL;
    m_ColumnIndices = NULL;
    m_nMaxEntries = 0;
    return false;
  }
  
  m_nRows = nRows;
  m_nCols = nCols;
  if (bSetData) {
    Dim[0] = nRows;
    Dim[1] = nCols;
  }

  icUInt32Number coloffset = 2*sizeof(icUInt16Number) + (nRows+1)*sizeof(icUInt32Number);
  icUInt16Number nTypeSize = m_Data->size();

  if (coloffset+(nTypeSize-1) > m_nRawSize || !nTypeSize) {
    m_nRows = 0;
    m_nCols = 0;
    if (bSetData) {
      Dim[0] = 0;
      Dim[1] = 0;
    }
    delete m_Data;
    m_Data = NULL;
    m_RowStart = NULL;
    m_ColumnIndices = NULL;
    m_nMaxEntries = 0;
    return false;
  }

  m_nMaxEntries = (icUInt32Number)((m_nRawSize - coloffset - (nTypeSize-1)) / (nTypeSize+sizeof(icUInt16Number)));

  icUInt32Number dataoffset = ((icUInt32Number)((coloffset + m_nMaxEntries*sizeof(icUInt16Number) + nTypeSize-1) / nTypeSize)) * nTypeSize;

  m_RowStart = (icUInt16Number*)(m_pMatrix + 2*sizeof(icUInt16Number));
  m_ColumnIndices = (icUInt16Number*)(m_pMatrix + (3+m_nRows)*sizeof(icUInt16Number));

  m_Data->init(m_pMatrix+dataoffset);

  return true;
}

void CIccSparseMatrix::Clear()
{
  memset(m_pMatrix + 2*sizeof(icUInt16Number), 0, m_nRawSize-2*sizeof(icUInt16Number));
}

bool CIccSparseMatrix::Copy(const CIccSparseMatrix &mtx)
{
  if (!mtx.m_Data || !mtx.m_pMatrix)
    return false;

  if (!Init(mtx.m_nRows, mtx.m_nCols))
    return false;

  // m_RowStart is a u16* pointing at (m_nRows+1) u16 slots; copying with
  // sizeof(icUInt32Number) stomps 2× the allocated region (into the
  // adjacent m_ColumnIndices tail).
  memcpy(m_RowStart, mtx.m_RowStart, (m_nRows+1)*sizeof(icUInt16Number));
  icUInt32Number nEntries = m_RowStart[m_nRows];
  icUInt32Number i;

  for (i=0; i<nEntries; i++) {
    m_Data->set(i, mtx.m_Data->get(i));
  }

  return true;
}

bool CIccSparseMatrix::FillFromFullMatrix(icFloatNumber *pData)
{
  if (!m_Data)
    return false;

  Clear();

  int r, c;
  icUInt32Number nEntry = 0;

  for (r=0; r<(int)m_nRows; r++) {
    m_RowStart[r] = (icUInt16Number)nEntry;
    for (c=0; c<(int)m_nCols; c++) {
      if (icNotZero(*pData)) {
        if (nEntry+1 > m_nMaxEntries)
          return false;
        m_ColumnIndices[nEntry] = c;
        m_Data->set(nEntry, *pData);
        nEntry++;
      }
      pData++;
    }
  }
  m_RowStart[r] = (icUInt16Number)nEntry;

  return true;
}

bool CIccSparseMatrix::MultiplyVector(icFloatNumber *pResult, const icFloatNumber *pVector) const
{
  if (!m_Data)
    return false;

  int r;
  icUInt32Number e, le;

  // The row starts and column indices walked below come from the matrix data, which is
  // pixel content on the CIccPcsStepSrcSparseMatrix path, so bound them here rather than
  // trusting a caller to have validated them (#2581).
  //
  // Note the walk starts at slot 0 rather than at m_RowStart[0]: nothing requires a run
  // of row starts to begin at zero, and the leading slots are read as row 0's entries,
  // so they are bounded like every other entry (#2581 review).
  for (r=0, e=0; r<(int)m_nRows; r++) {
    icFloatNumber v=0.0f;

    le = m_RowStart[r+1];

    // m_nMaxEntries is the number of entry slots Init() sized from the raw buffer.
    if (le>m_nMaxEntries)
      return false;

    for (; e<le; e++) {
      // Column indices are zero-based, so m_nCols is one past the last column, and
      // pVector holds m_nCols values by contract.
      icUInt16Number c = m_ColumnIndices[e];

      if (c>=m_nCols)
        return false;

      v += m_Data->get(e)*pVector[c];
    }
    pResult[r]=v;
  }
  return true;
}


/**
 * Each row offset indexes this matrix's own column-index and data arrays, which
 * Init() sized for m_nMaxEntries entries.  The offsets come from the profile, so
 * a caller that walks them, as Interp() and Union() do, checks them first: they
 * must not decrease and must not pass m_nMaxEntries.
 */
bool CIccSparseMatrix::RowsWithinCapacity() const
{
  if (!m_RowStart || !m_ColumnIndices || !m_Data)
    return false;

  // Without rows this is also the number of entries
  if (m_RowStart[0] > m_nMaxEntries)
    return false;

  for (icUInt32Number row = 0; row < m_nRows; row++) {
    if (m_RowStart[row] > m_RowStart[row+1] ||
        m_RowStart[row+1] > m_nMaxEntries)
      return false;
  }
  return true;
}


bool CIccSparseMatrix::Interp(icFloatNumber d1, const CIccSparseMatrix &mtx1, icFloatNumber d2, const CIccSparseMatrix &mtx2)
{
  if (mtx1.m_nRows != mtx2.m_nRows || mtx1.m_nCols != mtx2.m_nCols)
    return false;

  // The tint path, CIccTagSparseMatrixArray::Interpolate(), reaches this with
  // matrices read from the profile that nothing has validated (#2991).
  if (!mtx1.RowsWithinCapacity() || !mtx2.RowsWithinCapacity())
    return false;

  if (mtx1.m_nRows != m_nRows || mtx2.m_nCols != m_nCols) {
    // bSetData=true: Init() otherwise allocates the accessor and points m_RowStart and
    // m_ColumnIndices into the destination buffer without writing the two leading words
    // that carry the row and column counts.  This function is the only thing that sizes
    // that buffer, so leaving them unwritten produced a result whose shape no reader
    // could recover -- every consumer takes the dimensions from those words, including
    // the bInitFromData constructor CIccPcsStepSrcSparseMatrix::Apply() uses, which then
    // saw a 0x0 matrix and silently multiplied nothing.  Reached from
    // CIccTagSparseMatrixArray::Interpolate(), the tint path for a sparse-matrix named
    // colour, whose entire output is this matrix.
    if (!Init(mtx1.m_nRows, mtx2.m_nCols, /*bSetData=*/true))
      return false;
  }

  icUInt32Number pos=0;
  int r=0, i, j;
  int fA, fB, nA, nB, offA, offB, iA, iB;

  for (r=0; r<(int)m_nRows; r++) {
    fA = (int)mtx1.m_RowStart[r];
    fB = (int)mtx2.m_RowStart[r];
    nA = (int)(mtx1.m_RowStart[r+1] - fA);
    // fB, not fA: this is mtx2's entry count for this row, so it must be measured from
    // mtx2's own row offset.  Subtracting mtx1's made nB wrong by however far the two
    // sparsity patterns had diverged -- zero only while both carry the identical
    // pattern, which is exactly why interpolating two same-shaped matrices looked
    // correct and two real ones did not.
    nB = (int)(mtx2.m_RowStart[r+1] - fB);

    m_RowStart[r] = (icUInt16Number)pos;

    if (nA && nB) {
      i=j=0;

      while(i<nA || j<nB) {
        if (pos >= m_nMaxEntries)
          return false;

        if (i<nA && j<nB) {
          offA = fA+i;
          offB = fB+j;
          iA = mtx1.m_ColumnIndices[offA];
          iB = mtx2.m_ColumnIndices[offB];

          if (iA<iB) {
            m_ColumnIndices[pos] = iA;
            m_Data->set(pos, d1*mtx1.m_Data->get(offA));
            i++;
          }
          else if (iB<iA) {
            m_ColumnIndices[pos] = iB;
            m_Data->set(pos, d2*mtx2.m_Data->get(offB));
            j++;
          }
          else {
            m_ColumnIndices[pos] = iA;
            m_Data->set(pos, d1*mtx1.m_Data->get(offA) + d2*mtx2.m_Data->get(offB));
            i++;
            j++;
          }
          pos++;
        }
        else if (i<nA) {
          offA = fA+i;
          iA = mtx1.m_ColumnIndices[offA];

          m_ColumnIndices[pos] = iA;
          m_Data->set(pos, d1 * mtx1.m_Data->get(offA));
          // Neither tail advanced i/j or pos, so once one side of a row ran out the
          // while(i<nA || j<nB) condition could never change: the loop spun forever
          // rewriting the same entry.  Only reachable when the two rows hold different
          // column sets, so no same-shaped pair ever hit it.
          i++;
          pos++;
        }
        else {
          offB = fB+j;
          iB = mtx2.m_ColumnIndices[offB];

          m_ColumnIndices[pos] = iB;
          m_Data->set(pos, d2 * mtx2.m_Data->get(offB));
          j++;
          pos++;
        }
      }
    }
    else if (nA) {
      if (pos+nA >= m_nMaxEntries)
        return false;

      // nA is an entry count; memcpy() wants bytes.  Copying nA bytes moved only half
      // the column indices (and none of the upper index bytes), leaving the rest of the
      // row pointing at whatever the destination buffer already held.
      memcpy(&m_ColumnIndices[pos], &mtx1.m_ColumnIndices[fA], nA*sizeof(icUInt16Number));
      
      for (i=0; i<nA; i++) {
        m_Data->set(pos++, d1 * mtx1.m_Data->get(fA+i));
      }
    }
    else if (nB) {
      if (pos+nB >= m_nMaxEntries)
        return false;

      memcpy(&m_ColumnIndices[pos], &mtx2.m_ColumnIndices[fB], nB*sizeof(icUInt16Number));

      for (i=0; i<nB; i++) {
        m_Data->set(pos++, d2 * mtx2.m_Data->get(fB+i));
      }
    }
    // [r+1], not [r]: this is the row's END offset, and the CSR convention every reader
    // here follows is that m_RowStart[r]..m_RowStart[r+1] bracket row r.  Writing it back
    // to [r] clobbered the start this iteration had just set, so each row's stored start
    // became the previous row's end -- MultiplyVector(), which reads m_RowStart[r+1] as
    // the row limit, then folded rows 0 and 1 into result[0] and shifted every later row
    // down by one, while m_RowStart[m_nRows] was never written at all so the final row
    // read a stale terminator and came out 0.  Also supplies the terminator that
    // GetNumEntries() reads.
    m_RowStart[r+1]=(icUInt16Number)pos;
  }

  return true;
}


bool CIccSparseMatrix::Union(const CIccSparseMatrix &mtx1, const  CIccSparseMatrix &mtx2)
{
  if (mtx1.m_nRows != mtx2.m_nRows || mtx1.m_nCols != mtx2.m_nCols)
    return false;

  // CIccTagSparseMatrixArray::Validate() calls this with a matrix it has already
  // reported as invalid and with the next one not yet checked (#2991).
  if (!mtx1.RowsWithinCapacity() || !mtx2.RowsWithinCapacity())
    return false;

  if (mtx1.m_nRows != m_nRows || mtx2.m_nCols != m_nCols) {
    // bSetData=true: Init() otherwise points m_RowStart and m_ColumnIndices into the
    // destination buffer without writing the two leading words that carry the row and
    // column counts, and every reader recovers the shape from those -- so the union
    // came back describing a 0x0 matrix.  Same fault, and same fix, as Interp().
    if (!Init(mtx1.m_nRows, mtx2.m_nCols, /*bSetData=*/true))
      return false;
  }

  icUInt32Number pos=0;
  int r=0, i, j;
  int fA, fB, nA, nB, offA, offB, iA, iB;

  for (r=0; r<(int)m_nRows; r++) {
    fA = (int)mtx1.m_RowStart[r];
    fB = (int)mtx2.m_RowStart[r];
    nA = (int)(mtx1.m_RowStart[r+1] - fA);
    // fB, not fA: mtx2's entry count for this row has to be measured from mtx2's own
    // row offset.  Correct only while both patterns are identical.
    nB = (int)(mtx2.m_RowStart[r+1] - fB);

    m_RowStart[r] = (icUInt16Number)pos;

    if (nA && nB) {
      i=j=0;

      while(i<nA || j<nB) {
        if (pos >= m_nMaxEntries)
          return false;

        if (i<nA && j<nB) {
          offA = fA+i;
          offB = fB+j;
          iA = mtx1.m_ColumnIndices[offA];
          iB = mtx2.m_ColumnIndices[offB];

          if (iA<iB) {
            m_ColumnIndices[pos] = iA;
            m_Data->set(pos, 1.0f);
            i++;
          }
          else if (iB<iA) {
            m_ColumnIndices[pos] = iB;
            m_Data->set(pos, 1.0f);
            j++;
          }
          else {
            m_ColumnIndices[pos] = iA;
            m_Data->set(pos, 1.0f);
            i++;
            j++;
          }
          pos++;
        }
        else if (i<nA) {
          offA = fA+i;
          iA = mtx1.m_ColumnIndices[offA];

          m_ColumnIndices[pos] = iA;
          m_Data->set(pos, 1.0f);
          // Neither tail advanced i/j or pos, so once one side of a row ran out the
          // while(i<nA || j<nB) condition could never change: an infinite loop
          // (CWE-835), reachable from CIccTagSparseMatrixArray::Validate() on any
          // sparse tag holding two or more differently-patterned matrices.
          i++;
          pos++;
        }
        else {
          offB = fB+j;
          iB = mtx2.m_ColumnIndices[offB];

          m_ColumnIndices[pos] = iB;
          m_Data->set(pos, 1.0f);
          j++;
          pos++;
        }
      }
    }
    else if (nA) {
      if (pos+nA >= m_nMaxEntries)
        return false;

      // nA is an entry count; memcpy() wants bytes.
      memcpy(&m_ColumnIndices[pos], &mtx1.m_ColumnIndices[fA], nA*sizeof(icUInt16Number));

      for (i=0; i<nA; i++) {
        m_Data->set(pos++, 1.0f);
      }
    }
    else if (nB) {
      if (pos+nB >= m_nMaxEntries)
        return false;

      memcpy(&m_ColumnIndices[pos], &mtx2.m_ColumnIndices[fB], nB*sizeof(icUInt16Number));

      for (i=0; i<nB; i++) {
        m_Data->set(pos++, 1.0f);
      }
    }
    // [r+1], not [r]: this is the row's END offset, and m_RowStart[r]..m_RowStart[r+1]
    // bracket row r.  Writing it to [r] clobbered the start set above, shifted every
    // row by one, and left m_RowStart[m_nRows] -- the terminator GetNumEntries()
    // reads -- never written.
    m_RowStart[r+1]=(icUInt16Number)pos;
  }

  return true;
}


bool CIccSparseMatrix::IsValid()
{
  if (!m_Data || !m_RowStart || !m_ColumnIndices)
    return false;

  int r, i;

  for (r=0; r<(int)m_nRows; r++) {
    // Bound every row-start against the allocated column-index capacity BEFORE
    // m_RowStart[r+1] is used as the inner-loop bound below. A corrupt, non-
    // monotonic m_RowStart (e.g. {0, 0xffff, 5}) otherwise drives the
    // m_ColumnIndices[] walk out of bounds on this row before the descending-
    // offset check on a *later* row can reject it (heap OOB read; #1792 review of
    // the #1791 fix). m_nMaxEntries is the number of column-index slots Init()
    // sized from the raw buffer, so any offset above it cannot be a real entry
    // index. This also hardens every other caller of IsValid() (e.g. the XML and
    // JSON sparse-matrix serializers), not just the one that surfaced it.
    if (m_RowStart[r] > m_nMaxEntries || m_RowStart[r+1] > m_nMaxEntries)
      return false;

    if (m_RowStart[r]>m_RowStart[r+1])
      return false;

    // Empty-row case: skip both the inner loop AND the post-loop
    // column-range check. Otherwise `i` is either uninitialised on
    // the first outer iteration (r=0) or stale from the previous
    // iteration, and `m_ColumnIndices[i]` reads from a garbage offset.
    if (m_RowStart[r+1] == m_RowStart[r])
      continue;

    for (i=m_RowStart[r]; i<(int)m_RowStart[r+1]-1; i++) {
      if (m_ColumnIndices[i]>=m_ColumnIndices[i+1] || m_ColumnIndices[i]>=m_nCols)
        return false;
    }
    // Column indices are zero-based, so m_nCols itself is one past the last column
    // (#2581).
    if (m_ColumnIndices[i]>=m_nCols)
      return false;
  }
  return true;
}

icUInt32Number CIccSparseMatrix::MaxEntries(icUInt32Number nMemSize, icUInt16Number nRows, icUInt8Number nTypeSize)
{
  return (nMemSize - 4 - 4*(nRows+1) - (nTypeSize-1)) / (nTypeSize+2);
}

icUInt32Number CIccSparseMatrix::MemSize(icUInt32Number nMaxEntries, icUInt16Number nRows, icUInt8Number nTypeSize)
{
  if (nTypeSize == 0)
    return 0;
  icUInt32Number off = ((4 + 4*(nRows+1) + 2*nMaxEntries + (nTypeSize-1))/nTypeSize)*nTypeSize;
  return off + nTypeSize*nMaxEntries;
}

icUInt8Number CIccSparseMatrix::EntrySize(icSparseMatrixType nType)
{
  switch(nType) {
    case icSparseMatrixUInt8:
      return sizeof(icUInt8Number);

    case icSparseMatrixUInt16:
      return sizeof(icUInt16Number);

    case icSparseMatrixFloat16:
      return sizeof(icFloat16Number);

    case icSparseMatrixFloat32:
      return sizeof(icFloat16Number);

    case icSparseMatrixFloatNum:
      return sizeof(icFloatNumber);

    default:
      break;
  }

  return 0;
}
