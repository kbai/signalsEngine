#pragma once

#include <vector>

#include <gsl/gsl>

#include "mkl.h"
#include "mkl_types.h"

namespace muse2_rates::cgnode::short_term_interest_rate_curve
{
  class CurveCalculator
  {
  public:
    struct Inputs
    {
      uint32_t outrightSize{0};
      uint32_t spreadSize{0};
      uint32_t butterflySize{0};
      uint32_t packSize{0};
      uint32_t bundleSize{0};

      std::vector<MKL_INT> rowIndexB;
      std::vector<MKL_INT> columnIndexB;
      std::vector<double> valuesB;
      std::vector<MKL_INT> rowIndexF;
      std::vector<MKL_INT> columnIndexF;
      std::vector<double> valuesF;
      std::vector<MKL_INT> rowIndexS;
      std::vector<MKL_INT> columnIndexS;
      std::vector<double> valuesS;
      std::vector<double> valuesLiquidMidAdjs;
    };

    CurveCalculator() = default;
    ~CurveCalculator();

    CurveCalculator(const CurveCalculator& /*o*/) = default;
    CurveCalculator(CurveCalculator&& /*o*/) = delete;
    CurveCalculator& operator=(const CurveCalculator& /*o*/) = default;
    CurveCalculator& operator=(CurveCalculator&& /*o*/) = delete;

    void initialize(Inputs&& inputs);

    void operator()(const std::vector<double>& valuesW, std::vector<double>& valuesM, std::vector<double>& valuesY);

  private:
    void createSparseCsr(int numRows, int numColumns, std::vector<MKL_INT>& rowIndex, std::vector<MKL_INT>& columnIndex,
        std::vector<double>& values, bool isTranspose, sparse_matrix_t& csr);

    uint32_t m_outrightSize{0};
    uint32_t m_constraintSize{0};
    uint32_t m_universeSize{0};

    struct matrix_descr m_descrGeneral
    {};

    std::vector<double> m_liqMidAdjs; // [U]
    std::vector<double> m_valuesZ;    // [C]
    std::vector<double> m_valuesD;    // [O]
    std::vector<double> m_valuesA;    // [O*O] - dense
    std::vector<int> m_ipiv;          // [O]

    sparse_matrix_t m_csrB{};           // [CxU]
    sparse_matrix_t m_csrF{};           // [UxO]
    sparse_matrix_t m_csrS{};           // [CxO]
    sparse_matrix_t m_csrSTranspose{};  // [OxC]
    sparse_matrix_t m_csrWConstraint{}; // [CxC] - diagonal
    sparse_matrix_t m_csrC{};           // [OxC]
  };
} // namespace muse2_rates::cgnode::short_term_interest_rate_curve

#include "CurveCalculator_ipp.hpp"
