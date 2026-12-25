// infinit — geometry topic dispatcher.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "workbenches/topics.hpp"

namespace ode {

Result solveGeometryTopic(const TopicRequest& req);

// Phase 1 — Foundational Euclidean & Analytic Geometry (Groups 0 & 1)
Result geomTriangleSolverTopic(const TopicRequest& req);
Result geomTriangleCentersTopic(const TopicRequest& req);
Result geomCircleTheoremsTopic(const TopicRequest& req);
Result geomPolygonMetricsTopic(const TopicRequest& req);
Result geomSimilarityRatiosTopic(const TopicRequest& req);
Result geomComplexPlaneTopic(const TopicRequest& req);
Result geomSolids3dTopic(const TopicRequest& req);
Result geomLine2dTopic(const TopicRequest& req);
Result geomVectors3dTopic(const TopicRequest& req);
Result geomLinePlane3dTopic(const TopicRequest& req);
Result geomSphere3dTopic(const TopicRequest& req);
Result geomCoordsConvertTopic(const TopicRequest& req);

// Phase 2 — Curves & ODE Geometry (Group 3 & Group 5 Base)
Result geomCurve2dDiffTopic(const TopicRequest& req);
Result geomOsculatingEvoluteTopic(const TopicRequest& req);
Result geomFrenet3dTopic(const TopicRequest& req);
Result geomArcReparamTopic(const TopicRequest& req);
Result geomIsoclinesTopic(const TopicRequest& req);
Result geomPhaseGeometryTopic(const TopicRequest& req);

// Phase 3 — Linear Algebra Bridge: Transforms, Conics & Quadrics (Group 2)
Result geomTransform2dTopic(const TopicRequest& req);
Result geomTransform3dTopic(const TopicRequest& req);
Result geomConicClassifyTopic(const TopicRequest& req);
Result geomConicPropertiesTopic(const TopicRequest& req);
Result geomQuadricClassifyTopic(const TopicRequest& req);
Result geomQuadraticFormTopic(const TopicRequest& req);
Result geomLeastSquaresFitTopic(const TopicRequest& req);

// Phase 4 — Differential Geometry of Surfaces & Geodesics (Group 4 & Group 5 Adv)
Result geomSurfaceTangentTopic(const TopicRequest& req);
Result geomFirstFundamentalTopic(const TopicRequest& req);
Result geomSecondFundamentalTopic(const TopicRequest& req);
Result geomSurfaceCurvatureTopic(const TopicRequest& req);
Result geomSurfaceCurvesTopic(const TopicRequest& req);
Result geomChristoffelTopic(const TopicRequest& req);
Result geomGeodesicsTopic(const TopicRequest& req);
Result geomGlobalSurfaceTopic(const TopicRequest& req);
Result geomRiemannMetricTopic(const TopicRequest& req);

// Phase 5 — Projective, Algebraic & Computational Geometry (Group 6)
Result geomProjective2dTopic(const TopicRequest& req);
Result geomBarycentricTopic(const TopicRequest& req);
Result geomResultantElimTopic(const TopicRequest& req);
Result geomBezierSplineTopic(const TopicRequest& req);
Result geomVoronoiDelaunayTopic(const TopicRequest& req);
Result geomPolygonClipTopic(const TopicRequest& req);
Result geomConvexHullTopic(const TopicRequest& req);
Result geomMeshSimplifyTopic(const TopicRequest& req);

}  // namespace ode
