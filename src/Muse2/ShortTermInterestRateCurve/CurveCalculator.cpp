#include "CurveCalculator.hpp"

namespace muse2_rates::cgnode::short_term_interest_rate_curve
{
  void CurveCalculator::initialize(Inputs&& inputs)
  {
    // Setup the required sizes
    m_outrightSize = inputs.outrightSize;
    m_constraintSize = inputs.spreadSize + inputs.butterflySize + inputs.packSize + inputs.bundleSize;
    m_universeSize = m_outrightSize + m_constraintSize;

    // liquidMidAdj into outright price space
    m_liqMidAdjs = inputs.valuesLiquidMidAdjs;

    // General Matrix
    m_descrGeneral.type = SPARSE_MATRIX_TYPE_GENERAL;

    // m_valuesZ [C]
    m_valuesZ.resize(m_constraintSize);
    Expects(m_valuesZ.capacity() == m_constraintSize);
    Expects(m_valuesZ.size() == m_constraintSize);

    // m_valuesD [O]
    m_valuesD.resize(m_outrightSize);
    Expects(m_valuesD.capacity() == m_outrightSize);
    Expects(m_valuesD.size() == m_outrightSize);

    // m_valuesA [O*O]
    m_valuesA.resize(m_outrightSize * m_outrightSize);
    Expects(m_valuesA.capacity() == (m_outrightSize * m_outrightSize));
    Expects(m_valuesA.size() == (m_outrightSize * m_outrightSize));

    // m_ipiv; [O]
    m_ipiv.resize(m_outrightSize);
    Expects(m_ipiv.capacity() == m_outrightSize);
    Expects(m_ipiv.size() == m_outrightSize);

    // Create B [CxU]
    //----------------
    createSparseCsr(
        m_constraintSize, m_universeSize, inputs.rowIndexB, inputs.columnIndexB, inputs.valuesB, false, m_csrB);

    // Create F [UxO]
    //----------------
    createSparseCsr(
        m_universeSize, m_outrightSize, inputs.rowIndexF, inputs.columnIndexF, inputs.valuesF, false, m_csrF);

    // Create S [CxO]  and Stranspose [OxC]
    //--------------------------------------
    createSparseCsr(
        m_constraintSize, m_outrightSize, inputs.rowIndexS, inputs.columnIndexS, inputs.valuesS, false, m_csrS);
    createSparseCsr(
        m_constraintSize, m_outrightSize, inputs.rowIndexS, inputs.columnIndexS, inputs.valuesS, true, m_csrSTranspose);

    // Create WConstraint structure (Diagonal) [CxC]
    //----------------------------------------------
    // rowIndexWConstraint
    std::vector<MKL_INT> rowIndexWConstraint;
    rowIndexWConstraint.resize(m_constraintSize);
    Expects(rowIndexWConstraint.size() == m_constraintSize);
    // columnIndexWConstraint
    std::vector<MKL_INT> columnIndexWConstraint;
    columnIndexWConstraint.resize(m_constraintSize);
    Expects(columnIndexWConstraint.size() == m_constraintSize);
    // valuesWConstraint
    std::vector<double> valuesWConstraint;
    valuesWConstraint.resize(m_constraintSize);
    Expects(valuesWConstraint.size() == m_constraintSize);
    // Setup as diagonal structure rowIndexWConstraint, columnIndexWConstraint and valuesWConstraint
    for (auto i = uint32_t{0}; i < m_constraintSize; ++i)
    {
      rowIndexWConstraint[i] = i;
      columnIndexWConstraint[i] = i;
      valuesWConstraint[i] = 1.0;
    }
    createSparseCsr(m_constraintSize, m_constraintSize, rowIndexWConstraint, columnIndexWConstraint, valuesWConstraint,
        false, m_csrWConstraint);

    // Create C structure [OxC] ... Computation finalized with updated values in WConstraint in hot-path
    //--------------------------------------------------------------------------------------------------
    // [OxC]     = [OxC]         * [CxC]
    // matrix(C) =  matrix(S)^T  * matrix(WComp)  --> BLAS-3
    sparse_status_t status;
    status = mkl_sparse_sp2m(SPARSE_OPERATION_NON_TRANSPOSE, m_descrGeneral, m_csrSTranspose,
        SPARSE_OPERATION_NON_TRANSPOSE, m_descrGeneral, m_csrWConstraint, SPARSE_STAGE_NNZ_COUNT, &m_csrC);
    Expects(status == SPARSE_STATUS_SUCCESS);
  }

  CurveCalculator::~CurveCalculator()
  {
    sparse_status_t status;

    status = mkl_sparse_destroy(m_csrB);
    Expects(status == SPARSE_STATUS_SUCCESS);

    status = mkl_sparse_destroy(m_csrF);
    Expects(status == SPARSE_STATUS_SUCCESS);

    status = mkl_sparse_destroy(m_csrS);
    Expects(status == SPARSE_STATUS_SUCCESS);

    status = mkl_sparse_destroy(m_csrSTranspose);
    Expects(status == SPARSE_STATUS_SUCCESS);

    status = mkl_sparse_destroy(m_csrWConstraint);
    Expects(status == SPARSE_STATUS_SUCCESS);

    status = mkl_sparse_destroy(m_csrC);
    Expects(status == SPARSE_STATUS_SUCCESS);

    mkl_free_buffers();
  }

  void CurveCalculator::createSparseCsr(int numRows, int numColumns, std::vector<MKL_INT>& rowIndex,
      std::vector<MKL_INT>& columnIndex, std::vector<double>& values, bool isTranspose, sparse_matrix_t& csr)
  {
    sparse_status_t status;

    sparse_matrix_t coo;
    status = mkl_sparse_d_create_coo(&coo, SPARSE_INDEX_BASE_ZERO, numRows, numColumns, values.size(), rowIndex.data(),
        columnIndex.data(), values.data());
    Expects(status == SPARSE_STATUS_SUCCESS);

    sparse_operation_t operation{SPARSE_OPERATION_NON_TRANSPOSE};
    if (isTranspose)
    {
      operation = SPARSE_OPERATION_TRANSPOSE;
    }
    status = mkl_sparse_convert_csr(coo, operation, &csr);
    Expects(status == SPARSE_STATUS_SUCCESS);

    status = mkl_sparse_destroy(coo);
    Expects(status == SPARSE_STATUS_SUCCESS);
  }
} // namespace muse2_rates::cgnode::short_term_interest_rate_curve
