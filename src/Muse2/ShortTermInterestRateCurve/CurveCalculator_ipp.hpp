#pragma once

#include "CurveCalculator.hpp"

namespace muse2_rates::cgnode::short_term_interest_rate_curve
{
  inline void CurveCalculator::operator()(
      const std::vector<double>& valuesW, std::vector<double>& valuesM, std::vector<double>& valuesY)
  {
    sparse_status_t status;

    for (auto i = uint32_t{0}; i < m_constraintSize; ++i)
    {
      // Update m_csrWConstraint diagonal
      status = mkl_sparse_d_set_value(m_csrWConstraint, i, i, valuesW[i + m_outrightSize]);
      Expects(status == SPARSE_STATUS_SUCCESS);

      // Adjustment for structures, convert everything to outright space and add closes for pack and bundles
      valuesM[i + m_outrightSize] = valuesM[i + m_outrightSize] / 100.0 + m_liqMidAdjs[i + m_outrightSize];
    }

    // [C]       = [CxU]     * [U]
    // vector(Z) = matrix(B) * vector(M)  --> BLAS-2
    status = mkl_sparse_d_mv(
        SPARSE_OPERATION_NON_TRANSPOSE, 1.0, m_csrB, m_descrGeneral, valuesM.data(), 0.0, m_valuesZ.data());
    Expects(status == SPARSE_STATUS_SUCCESS);

    // [OxC]     = [OxC]       * [CxC]
    // matrix(C) = matrix(S)^T * matrix(WConstraint)  --> BLAS-3
    status = mkl_sparse_sp2m(SPARSE_OPERATION_NON_TRANSPOSE, m_descrGeneral, m_csrSTranspose,
        SPARSE_OPERATION_NON_TRANSPOSE, m_descrGeneral, m_csrWConstraint, SPARSE_STAGE_FINALIZE_MULT, &m_csrC);
    Expects(status == SPARSE_STATUS_SUCCESS);

    // [O]       = [OxC]     * [C]
    // vector(D) = matrix(C) * vector(Z)  --> BLAS-2
    status = mkl_sparse_d_mv(
        SPARSE_OPERATION_NON_TRANSPOSE, 1.0, m_csrC, m_descrGeneral, m_valuesZ.data(), 0.0, m_valuesD.data());
    Expects(status == SPARSE_STATUS_SUCCESS);

    // [OxO]           = [OxC]     * [CxO]
    // dense-matrix(A) = matrix(C) * matrix(S)
    status = mkl_sparse_d_spmmd(
        SPARSE_OPERATION_NON_TRANSPOSE, m_csrC, m_csrS, SPARSE_LAYOUT_ROW_MAJOR, m_valuesA.data(), m_outrightSize);
    Expects(status == SPARSE_STATUS_SUCCESS);

    // [OxO]           = [OxO]           + [O]  (diagonal is outright)
    // dense-matrix(A) = dense-matrix(A) + vector(W)
    for (auto i = uint32_t{0}; i < m_outrightSize; ++i)
    {
      m_valuesA[(i * m_outrightSize) + i] += valuesW[i];
    }

    lapack_int errorCode;
    //                 [OxO] * [O] = [O]
    // solve equation    A   *  X  =  D, results stored in D
    errorCode = LAPACKE_dsytrf(LAPACK_ROW_MAJOR, 'L', m_outrightSize, m_valuesA.data(), m_outrightSize, m_ipiv.data());
    Expects(errorCode == 0);
    errorCode = LAPACKE_dsytrs(
        LAPACK_ROW_MAJOR, 'L', m_outrightSize, 1, m_valuesA.data(), m_outrightSize, m_ipiv.data(), m_valuesD.data(), 1);
    Expects(errorCode == 0);

    // [U] = [UxO] * [O]
    //  Y  =   F   *  D
    status = mkl_sparse_d_mv(
        SPARSE_OPERATION_NON_TRANSPOSE, 1.0, m_csrF, m_descrGeneral, m_valuesD.data(), 0.0, valuesY.data());
    Expects(status == SPARSE_STATUS_SUCCESS);

    // [U] = [U] - [C]
    //  Y  =  Y  -  Z  (special subtraction for only Y - Constraint-Part)
    for (auto i = m_outrightSize; i < m_universeSize; ++i)
    {
      valuesM[i] = (valuesM[i] - m_liqMidAdjs[i]) * 100.0;
      valuesY[i] = (valuesY[i] - m_valuesZ[i - m_outrightSize]) * 100.0 + valuesM[i];
    }
    // [U] = [U] + [U]
    // Y = Y + M (back to price space from adjustment space)
    for (auto i = uint32_t{0}; i < m_outrightSize; ++i)
    {
      valuesY[i] += valuesM[i];
    }
  }

} // namespace muse2_rates::cgnode::short_term_interest_rate_curve
