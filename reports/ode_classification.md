# ODE classification audit

Corpus: 406 equations generated from their construction (`python/bughunt/ode_corpus.py`).
Engine: `core/build/lib/libodecore.so`.

**Accuracy: 406/406 = 100.0%** (gate: 95%).

| Family | Cases | Pass | Fail |
|---|---:|---:|---:|
| bernoulli | 14 | 14 | 0 |
| cauchy_euler | 13 | 13 | 0 |
| cc_homogeneous | 24 | 24 | 0 |
| clairaut | 2 | 2 | 0 |
| direct_integration | 8 | 8 | 0 |
| exact_first_order | 6 | 6 | 0 |
| homogeneous_first_order | 4 | 4 | 0 |
| linear_first_order | 31 | 31 | 0 |
| missing_x | 4 | 4 | 0 |
| missing_y | 20 | 20 | 0 |
| notation | 10 | 10 | 0 |
| separable | 49 | 49 | 0 |
| uc | 207 | 207 | 0 |
| vp | 14 | 14 | 0 |

## Confusion matrix (expected → actual)

| Expected | Actual | Count |
|---|---|---:|
| linear_cc/undetermined_coefficients | linear_cc/undetermined_coefficients | 235 |
| separable/separable | separable/separable | 49 |
| linear_cc/characteristic_equation | linear_cc/characteristic_equation | 25 |
| linear/integrating_factor | linear/integrating_factor | 22 |
| linear_cc/variation_of_parameters | linear_cc/variation_of_parameters | 15 |
| bernoulli/bernoulli | bernoulli/bernoulli | 14 |
| linear_higher/cauchy_euler | linear_higher/cauchy_euler | 13 |
| direct_integration/direct_integration | direct_integration/direct_integration | 8 |
| ('linear', 'exact')/('integrating_factor', 'exact') **←** | linear/integrating_factor | 6 |
| exact/exact | exact/exact | 6 |
| ('linear', 'exact')/('integrating_factor', 'exact') **←** | exact/exact | 3 |
| ('homogeneous', 'bernoulli')/('homogeneous_substitution', 'bernoulli') **←** | bernoulli/bernoulli | 3 |
| ('reduction_missing_x', 'reduction_missing_y', 'linear_cc')/('reduction_of_order', 'characteristic_equation') **←** | reduction_missing_y/reduction_of_order | 3 |
| clairaut/clairaut | clairaut/clairaut | 2 |
| homogeneous/homogeneous_substitution | homogeneous/homogeneous_substitution | 1 |
| ('reduction_missing_x', 'reduction_missing_y', 'linear_cc')/('reduction_of_order', 'characteristic_equation') **←** | linear_cc/characteristic_equation | 1 |
