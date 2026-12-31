import 'package:flutter/material.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

part 'models.dart';
part 'ode_catalog.dart';
part 'linear_algebra_catalog.dart';
part 'dynamical_systems_catalog.dart';
part 'transforms_catalog.dart';
part 'pde_catalog.dart';
part 'special_functions_catalog.dart';
part 'bvp_catalog.dart';
part 'calculus_catalog.dart';
part 'geometry_elementary_catalog.dart';
part 'geometry_analytic_catalog.dart';
part 'discrete_mathematics_catalog.dart';
part 'probability_statistics_catalog.dart';

final kTopicCatalog = <String, TopicSpec>{
  ..._odeFirstOrderCatalog,
  ..._linearAlgebraCatalog,
  ..._dynamicalSystemsCatalog,
  ..._transformsFourierSeriesCatalog,
  ..._pdeCatalog,
  ..._transformsLaplaceCatalog,
  ..._odeAdvancedCatalog,
  ..._specialFunctionsCatalog,
  ..._odeSystemsCatalog,
  ..._dynamicalSystemsAdvancedCatalog,
  ..._bvpCatalog,
  ..._specialFunctionSeriesCatalog,
  ..._bvpOrthogonalSeriesCatalog,
  ..._transformsFourierConvergenceCatalog,
  ..._pdeDerivationsCatalog,
  ..._calculusCatalog,
  ..._geometryElementaryCatalog,
  ..._geometryAnalyticCatalog,
  ..._discreteMathematicsCatalog,
  ..._probabilityStatisticsCatalog,
};

@visibleForTesting
List<Map<String, TopicSpec>> get kTopicCatalogParts => [
  _odeFirstOrderCatalog,
  _linearAlgebraCatalog,
  _dynamicalSystemsCatalog,
  _transformsFourierSeriesCatalog,
  _pdeCatalog,
  _transformsLaplaceCatalog,
  _odeAdvancedCatalog,
  _specialFunctionsCatalog,
  _odeSystemsCatalog,
  _dynamicalSystemsAdvancedCatalog,
  _bvpCatalog,
  _specialFunctionSeriesCatalog,
  _bvpOrthogonalSeriesCatalog,
  _transformsFourierConvergenceCatalog,
  _pdeDerivationsCatalog,
  _calculusCatalog,
  _geometryElementaryCatalog,
  _geometryAnalyticCatalog,
  _discreteMathematicsCatalog,
  _probabilityStatisticsCatalog,
];
