#include "consistencyfactordeclarations.h"

#include "UnitsModule/measurementunitmanager.h"

namespace FlowConsistencyFactorUnits {
    IMPLEMENT_MEASUREMENT_UNIT(FactorPascals,               TR(MeasurementTr::tr("factor*pascals")),                TR(MeasurementTr::tr("Pa∙s^n")),        1.0)
    IMPLEMENT_MEASUREMENT_UNIT(FactorPoundsPerSquareFeet,   TR(MeasurementTr::tr("factor*pounds-force/sq.feet")),   TR(MeasurementTr::tr("lb∙s^n/ft2")),    47.880172)

    // Tolerance for fuzzyIsNull(K): 1e-5 Pa·s^n ≈ 0.01 cP - 2 orders of magnitude below water viscosity (Newtonian: K = PV ≈ 1e-3 Pa·s)
    // and less than the minimum K in the UI (0.0001 lb·s^n/ft² ≈ 4.8e-3 Pa·s^n). WPS_EPSILON (0.003) and the display precision do not fit:
    // both are greater than water viscosity.
    IMPLEMENT_GLOBAL(double, Precision, FactorPascals.FromUnitToBase(1e-5));
}

IMPLEMENT_MEASUREMENT(FlowConsistencyFactor, TR(MeasurementTr::tr("Flow Consistency Factor")))
