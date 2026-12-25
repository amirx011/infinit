// infinit — curriculum topic workbench.
// SPDX-License-Identifier: Apache-2.0
#include "workbenches/topics.hpp"

#include "geometry/geometry.hpp"

#include "differential_equations/ode/series_solutions.hpp"
#include "differential_equations/ode/advanced_symbolic.hpp"
#include "differential_equations/ode/linear_systems.hpp"
#include "algebra/linear_algebra/linalg.hpp"
#include "differential_equations/dynamical_systems/dynamical_systems.hpp"
#include "differential_equations/boundary_value/bvp.hpp"
#include "differential_equations/boundary_value/special_series.hpp"
#include "differential_equations/pde/pde_series.hpp"
#include "differential_equations/pde/pde_numeric.hpp"
#include "differential_equations/pde/pde_advanced.hpp"
#include "analysis/calculus/calculus_topics.hpp"
#include "analysis/transforms/advanced_transforms.hpp"
#include "workbenches/discrete_probability/topics_discrete.hpp"

#include "analysis/calculus/calculus_ext.hpp"
#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/expression/poly.hpp"
#include "foundation/presentation/topic_common.hpp"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

#include "workbenches/internal.hpp"

namespace ode {
using namespace topics_detail;

Result solveTopic(const TopicRequest& req) {
    const bool en = req.lang != "fa";
    const std::string& t = req.topic;
    try {
        if (isDiscreteTopic(t) || isProbabilityTopic(t)) {
            Result r = isDiscreteTopic(t) ? solveDiscreteTopic(req)
                                          : solveProbabilityTopic(req);
            syncVerified(r);
            return r;
        }
        if (t.rfind("geom_", 0) == 0) {
            Result r = solveGeometryTopic(req);
            syncVerified(r);
            return r;
        }
        if (t == "growth_decay") return growthDecay(req, en);
        if (t == "cooling") return newtonCooling(req, en);
        if (t == "logistic") return logistic(req, en);
        if (t == "mixing") return mixing(req, en);
        if (t == "spring_mass") return oscillator(req, en, false);
        if (t == "damped_oscillation") return oscillator(req, en, false);
        if (t == "circuit") return oscillator(req, en, true);
        if (t == "falling_body") return fallingBody(req, en);
        if (t == "polar_orthogonal_trajectories" || t == "polar_orthogonal" ||
            t == "polar_trajectories")
            return polarOrthogonalTopic(req, en);
        if (t == "isoclines" || t == "ode_isoclines" ||
            t == "isoclines_analytic")
            return isoclinesWorkbenchTopic(req, en);
        if (t == "ode_family" || t == "ode_from_family" ||
            t == "family_ode" || t == "curve_family_ode")
            return odeFamilyTopicPublic(req, en);
        if (t == "classic_curve" || t == "classic_curves")
            return classicCurveTopicPublic(req, en);
        if (t == "tractrix" || t == "catenary" || t == "pursuit_curve" ||
            t == "brachistochrone") {
            TopicRequest q = req;
            q.strs["curve"] = t == "pursuit_curve" ? "pursuit" : t;
            return classicCurveTopicPublic(q, en);
        }
        if (t == "quadratic_drag" || t == "quadratic_air_drag" ||
            t == "drag_quadratic")
            return quadraticDragTopic(req, en);
        if (t == "nonlinear_pendulum" || t == "pendulum")
            return nonlinearPendulumTopic(req, en);
        if (t == "logistic_harvesting" || t == "logistic_harvest" ||
            t == "harvesting")
            return logisticHarvestingTopic(req, en, false);
        if (t == "allee_effect" || t == "logistic_allee" || t == "allee")
            return logisticHarvestingTopic(req, en, true);
        if (t == "sir" || t == "sir_model" || t == "epidemic" ||
            t == "epidemiology")
            return epidemicTopic(req, en, false);
        if (t == "seir" || t == "seir_model")
            return epidemicTopic(req, en, true);
        if (t == "coupled_oscillators" || t == "coupled_oscillator" ||
            t == "normal_modes")
            return coupledOscillatorsTopic(req, en);
        if (t == "multi_tank_mixing" || t == "tank_cascade" ||
            t == "mixing_tanks")
            return multiTankMixingTopic(req, en);
        if (t == "torricelli" || t == "torricelli_law" ||
            t == "draining_tank")
            return torricelliTopicPublic(req, en);
        if (t == "euler") return numericalOde(req, en, NumMethod::Euler);
        if (t == "heun") return numericalOde(req, en, NumMethod::Heun);
        if (t == "rk4") return numericalOde(req, en, NumMethod::Rk4);
        if (t == "ode_numeric") return numericOdeTopic(req, en);
        if (t == "ode_event") return numericOdeTopic(req, en);
        if (t == "numeric_ode_system" || t == "ode_numeric_system")
            return numericOdeSystemTopic(req, en);
        if (t == "ode_complex" || t == "complex_ode")
            return numericOdeComplexTopic(req, en);
        if (t == "ode_dae") return numericDaeTopic(req, en);
        if (t == "ode_dde") return ddeTopic(req, en);
        if (t == "multistep") return multistep(req, en);
        if (t == "error_convergence") return errorConvergence(req, en);
        if (t == "linear_system") return linearSystem(req, en);
        if (t == "linear_solve") return linalgSolveTopic(req);
        if (t == "linalg_rank") return linalgRankTopic(req);
        if (t == "linalg_det") return linalgDetTopic(req);
        if (t == "linalg_inverse") return linalgInverseTopic(req);
        if (t == "linalg_lu") return linalgLuTopic(req);
        if (t == "linalg_span") return linalgSpanTopic(req);
        if (t == "linalg_independence") return linalgIndependenceTopic(req);
        if (t == "linalg_basis") return linalgBasisTopic(req);
        if (t == "linalg_coordinates") return linalgCoordinatesTopic(req);
        if (t == "linalg_change_basis") return linalgChangeBasisTopic(req);
        if (t == "linalg_subspace") return linalgSubspaceTopic(req);
        if (t == "linalg_projection") return linalgProjectionTopic(req);
        if (t == "linalg_gram_schmidt") return linalgGramSchmidtTopic(req);
        if (t == "linalg_qr") return linalgQrTopic(req);
        if (t == "linalg_least_squares") return linalgLeastSquaresTopic(req);
        if (t == "linalg_diagonalize") return linalgDiagonalizeTopic(req);
        if (t == "linalg_power") return linalgPowerTopic(req);
        if (t == "linalg_orthogonal_complement")
            return linalgOrthogonalComplementTopic(req);
        if (t == "linalg_graph") return linalgGraphTopic(req);
        if (t == "linalg_fft") return linalgFftTopic(req);
        if (t == "linalg_similarity") return linalgSimilarityTopic(req);
        if (t == "linalg_matrix_exp") return linalgMatrixExpTopic(req);
        if (t == "linalg_positive_definite")
            return linalgPositiveDefiniteTopic(req);
        if (t == "linalg_svd") return linalgSvdTopic(req);
        if (t == "linalg_norm") return linalgNormTopic(req);
        if (t == "linalg_power_iteration")
            return linalgPowerIterationTopic(req);
        if (t == "linalg_qr_algorithm") return linalgQrAlgorithmTopic(req);
        if (t == "linalg_iterative") return linalgIterativeTopic(req);
        if (t == "linalg_lp") return linalgLpTopic(req);
        if (t == "linalg_game") return linalgGameTopic(req);
        if (t == "linalg_symmetric") return linalgSymmetricTopic(req);
        if (t == "linalg_matrix_add") return linalgMatrixAddTopic(req);
        if (t == "linalg_matrix_subtract") return linalgMatrixSubtractTopic(req);
        if (t == "linalg_matrix_scalar") return linalgMatrixScalarTopic(req);
        if (t == "linalg_matrix_multiply") return linalgMatrixMultiplyTopic(req);
        if (t == "linalg_transpose") return linalgTransposeTopic(req);
        if (t == "linalg_trace") return linalgTraceTopic(req);
        if (t == "linalg_rref") return linalgRrefTopic(req);
        if (t == "linalg_gaussian") return linalgGaussianTopic(req);
        if (t == "linalg_numeric_solve") return linalgNumericSolveTopic(req);
        if (t == "linalg_numeric_inverse") return linalgNumericInverseTopic(req);
        if (t == "linalg_numeric_lu") return linalgNumericLuTopic(req);
        if (t == "linalg_numeric_qr") return linalgNumericQrTopic(req);
        if (t == "linalg_numeric_cholesky") return linalgNumericCholeskyTopic(req);
        if (t == "linalg_numeric_svd") return linalgNumericSvdTopic(req);
        if (t == "linalg_numeric_eigen") return linalgNumericEigenTopic(req);
        if (t == "linalg_numeric_least_squares") return linalgNumericLeastSquaresTopic(req);
        if (t == "linalg_numeric_norm") return linalgNumericNormTopic(req);
        if (t == "linalg_sparse_solve") return linalgSparseSolveTopic(req);
        if (t == "linalg_sparse_power") return linalgSparsePowerTopic(req);
        if (t == "linalg_complex_hermitian") return linalgComplexHermitianTopic(req);
        if (t == "linalg_schur_polar") return linalgSchurPolarTopic(req);
        if (t == "linalg_generalized_eigen") return linalgGeneralizedEigenTopic(req);
        if (t == "linalg_jordan") return linalgJordanTopic(req);
        if (t == "linalg_preconditioning") return linalgPreconditioningTopic(req);
        if (t == "linalg_krylov") return linalgKrylovTopic(req);
        if (t == "linalg_low_rank") return linalgLowRankTopic(req);
        if (t == "linalg_regularization") return linalgRegularizationTopic(req);
        if (t == "linalg_matrix_equations") return linalgMatrixEquationsTopic(req);
        if (t == "linalg_matrix_functions") return linalgMatrixFunctionsTopic(req);
        if (t == "linalg_tensor_ops") return linalgTensorOpsTopic(req);
        if (t == "linalg_matrix_calculus") return linalgMatrixCalculusTopic(req);
        if (t == "linalg_gershgorin") return linalgGershgorinTopic(req);
        if (t == "linalg_eigen_transforms") return linalgEigenTransformsTopic(req);
        if (t == "linalg_perturbation") return linalgPerturbationTopic(req);
        if (t == "linalg_structured") return linalgStructuredTopic(req);
        if (t == "linalg_markov") return linalgMarkovTopic(req);
        if (t == "linalg_orthogonal") return linalgOrthogonalTopic(req);
        if (t == "opt_rayleigh") return optRayleighTopic(req);
        if (t == "opt_kkt_qp") return optKktQpTopic(req);
        if (t == "opt_convex_2d") return optConvex2dTopic(req);
        if (t == "calc_inequality_verify") return calcInequalityVerifyTopic(req);
        if (t == "matrix_eigen") return matrixEigen(req, en);
        if (t == "phase_portrait") return phasePortrait(req, en);
        if (t == "critical_points") return criticalPoints(req, en);
        if (t == "predator_prey") return predatorPrey(req, en);
        if (t == "fourier_series") return fourierSeries(req, en);
        if (t == "heat") return heatEquation(req, en);
        if (t == "wave") return waveEquation(req, en);
        if (t == "laplace_pde") return laplacePde(req, en);
        if (t == "pde_first_order") return firstOrderPde(req, en);
        if (t == "pde_characteristics") return characteristicsPde(req, en);
        if (t == "pde_classify") return classifyPde(req, en);
        if (t == "pde_separation") return separationPde(req, en);
        if (t == "pde_heat_numeric") return pdeHeatNumericTopic(req, en);
        if (t == "pde_wave_numeric") return pdeWaveNumericTopic(req, en);
        if (t == "pde_mol") return pdeMolTopic(req, en);
        if (t == "pde_poisson_numeric") return pdePoissonNumericTopic(req, en);
        if (t == "pde_heat_2d") return pdeHeat2DNumericTopic(req, en);
        if (t == "pde_wave_2d") return pdeWave2DNumericTopic(req, en);
        if (t == "pde_heat_kernel" || t == "pde_heat_real" || t == "heat_kernel")
            return pdeHeatKernelTopic(req, en);
        if (t == "pde_burgers") return pdeBurgersTopic(req, en);
        if (t == "pde_quasilinear") return pdeQuasilinearTopic(req, en);
        if (t == "pde_disk") return pdeDiskTopic(req, en);
        if (t == "pde_annulus") return pdeAnnulusTopic(req, en);
        if (t == "pde_membrane") return pdeMembraneTopic(req, en);
        if (t == "pde_sphere") return pdeSphereTopic(req, en);
        if (t == "pde_poisson" || t == "pde_poisson_disk")
            return pdePoissonTopic(req, en);
        if (t == "pde_helmholtz" || t == "pde_helmholtz_disk")
            return pdeHelmholtzTopic(req, en);
        if (t == "pde_classify_var") return pdeClassifyVarTopic(req, en);
        if (t == "laplace") return laplaceTransform(req, en);
        if (t == "inverse_laplace") return inverseLaplace(req, en);
        if (t == "transform_derivatives") return transformDerivatives(req, en);
        if (t == "laplace_ivp") {
            const bool higher =
                req.nums.count("order") || req.strs.count("order") ||
                req.strs.count("coeffs") || req.strs.count("coefficients") ||
                req.strs.count("ics") || req.strs.count("y3") ||
                req.nums.count("y3") || req.nums.count("a3") ||
                req.strs.count("a3") || req.nums.count("w0") ||
                req.strs.count("w0") || req.nums.count("y2") ||
                req.strs.count("y2") || req.strs.count("ypp0");

            if (higher) return laplaceIvpHigherTopic(req, en);
            return laplaceIvp(req, en);
        }
        if (t == "laplace_ivp_higher" || t == "higher_order_laplace_ivp" ||
            t == "laplace_higher")
            return laplaceIvpHigherTopic(req, en);
        if (t == "laplace_system" || t == "laplace_systems" ||
            t == "system_laplace")
            return laplaceSystemTopic(req, en);
        if (t == "laplace_periodic" || t == "periodic_laplace" ||
            t == "periodic_functions")
            return laplacePeriodicTopic(req, en);
        if (t == "volterra" || t == "volterra_equation" ||
            t == "integro_differential" || t == "volterra_integral")
            return volterraTopic(req, en);
        if (t == "step_functions") return stepFunctions(req, en);
        if (t == "discontinuous_forcing") return discontinuousForcing(req, en);
        if (t == "impulse") return impulse(req, en);
        if (t == "convolution") return convolution(req, en);
        if (t == "fourier_transform") return fourierTransform(req, en);
        if (t == "fourier_symbolic" || t == "symbolic_fourier_transform" ||
            t == "symbolic_fourier")
            return fourierSymbolicTopic(req, en);
        if (t == "ode_linear") return odeLinear(req, en);
        if (t == "ode_stiff") return odeStiff(req, en);
        if (t == "series_power") return seriesPowerTopic(req);
        if (t == "series_singular_points") return seriesSingularPointsTopic(req);
        if (t == "series_frobenius") return seriesFrobeniusTopic(req);
        if (t == "euler_equations") return eulerEquationTopic(req);
        if (t == "special_legendre") return legendreTopic(req);
        if (t == "special_bessel") return besselTopic(req);
        if (t == "d_operator" || t == "inverse_operator" || t == "differential_operator")
            return dOperatorTopic(req, en);
        if (t == "singular_solutions" || t == "singular_solution")
            return singularSolutionsTopic(req, en);
        if (t == "abel_ode" || t == "abel_equation" || t == "abel")
            return abelTopic(req, en);
        if (t == "lie_symmetry" || t == "lie_point_symmetry" || t == "symmetry")
            return lieSymmetryTopic(req, en);
        if (t == "picard_lindelof" || t == "picard" || t == "picard_iteration")
            return picardLindelofTopic(req, en);
        if (t == "system_theory") return systemTheoryTopic(req);
        if (t == "system_complex_eigen") return systemComplexEigenTopic(req);
        if (t == "system_fundamental") return systemFundamentalTopic(req);
        if (t == "system_repeated") return systemRepeatedTopic(req);
        if (t == "system_nonhomogeneous") return systemNonhomogeneousTopic(req);
        if (t == "system_rk4") return systemRk4Topic(req);
        if (t == "competing_species") return competingSpeciesTopic(req);
        if (t == "liapunov") return liapunovTopic(req);
        if (t == "limit_cycle") return limitCycleTopic(req);
        if (t == "chaos_attractor") return chaosAttractorTopic(req);
        if (t == "local_linearization") return localLinearizationTopic(req);
        if (t == "bifurcation_analysis" || t == "bifurcation" ||
            t == "bifurcation_diagram" || t == "equilibrium_continuation")
            return bifurcationAnalysisTopic(req);
        if (t == "hamiltonian_system" || t == "hamiltonian" ||
            t == "gradient_system" || t == "gradient" ||
            t == "conservative_system")
            return hamiltonianGradientTopic(req);
        if (t == "bendixson_dulac" || t == "bendixson_dulac_criterion" ||
            t == "dulac" || t == "closed_orbit_criterion")
            return bendixsonDulacTopic(req);
        if (t == "bvp_two_point") return bvpTwoPointTopic(req);
        if (t == "bvp_occurrence") return bvpOccurrenceTopic(req);
        if (t == "sturm_liouville") return sturmLiouvilleTopic(req);
        if (t == "bvp_nonhomogeneous") return bvpNonhomogeneousTopic(req);
        if (t == "bvp_shooting" || t == "bvp_nonlinear_shooting") return bvpShootingTopic(req);
        if (t == "bvp_collocation" || t == "bvp_lobatto" || t == "bvp4c") return bvpCollocationTopic(req);
        if (t == "euler_bernoulli_beam" || t == "beam_bvp") return eulerBernoulliBeamTopic(req);
        if (t == "bvp_symbolic" || t == "bvp_greens_function" || t == "ode_greens_function") return bvpSymbolicTopic(req);
        if (t == "sturm_liouville_singular") return sturmLiouvilleSingularTopic(req);
        if (t == "bessel_series") return besselSeriesTopic(req);
        if (t == "orthogonal_series") return orthogonalSeriesTopic(req);
        if (t == "fourier_convergence") return fourierConvergenceTopic(req);
        if (t == "fourier_even_odd") return fourierEvenOddTopic(req);
        if (t == "heat_derivation") return heatDerivationTopic(req);
        if (t == "wave_derivation") return waveDerivationTopic(req);
        if (t == "heat_other_bc") return heatOtherBcTopic(req);
        if (t == "transcendental") return transcendentalTopic(req);
        if (t == "integration_techniques") return integrationTechniquesTopic(req);
        if (t == "complex_analysis") return complexAnalysisTopic(req);
    } catch (const std::exception& e) {
        Result r;
        r.ok = false;
        r.mode = "topic";
        failFrom(r, e, "topic");
        return r;
    }
    Result r;
    r.ok = false;
    r.mode = "topic";
    r.errorCode = "unknown_topic";
    return r;
}

} // namespace ode
