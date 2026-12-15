#include "balance.h"

#include <float.h>
#include <math.h>

#include "common/context.h"
#include "common/exitCodes.h"
#include "common/logging.h"
#include "state.h"

// Definition of global balance tracker struct
BalanceTracker balanceTracker;

static const double roundoffFactor = 8.0 * DBL_EPSILON;

void getMassTotals(double *carbon, double *nitrogen) {
  *carbon = (envi.plantWoodC + envi.plantCAccountingDelta) + envi.plantLeafC +
            envi.fineRootC + envi.coarseRootC + envi.soilC;
  if (ctx.litterPool) {
    *carbon += envi.litterC;
  }

  if (ctx.nitrogenCycle) {
    // Note: this is the one place where we use plantWoodC by itself; it's the
    // reason plantCAccountingDelta was created, so that we can ignore it here.
    *nitrogen =
        envi.plantWoodC / params.woodCN + envi.plantLeafC / params.leafCN +
        envi.fineRootC / params.fineRootCN + envi.coarseRootC / params.woodCN +
        envi.soilOrgN + envi.litterN + envi.minN + envi.plantStorageN;
  } else {
    *nitrogen = 0.0;
  }
}

static void getPoolRoundoff(double *carbon, double *nitrogen) {
  // Scale each operand before summing to avoid overflow for large pools.
  *carbon = roundoffFactor * fabs(envi.plantWoodC) +
            roundoffFactor * fabs(envi.plantCAccountingDelta) +
            roundoffFactor * fabs(envi.plantLeafC) +
            roundoffFactor * fabs(envi.fineRootC) +
            roundoffFactor * fabs(envi.coarseRootC) +
            roundoffFactor * fabs(envi.soilC);
  if (ctx.litterPool) {
    *carbon += roundoffFactor * fabs(envi.litterC);
  }

  *nitrogen = 0.0;
  if (ctx.nitrogenCycle) {
    *nitrogen = roundoffFactor * fabs(envi.plantWoodC / params.woodCN) +
                roundoffFactor * fabs(envi.plantLeafC / params.leafCN) +
                roundoffFactor * fabs(envi.fineRootC / params.fineRootCN) +
                roundoffFactor * fabs(envi.coarseRootC / params.woodCN) +
                roundoffFactor * fabs(envi.soilOrgN) +
                roundoffFactor * fabs(envi.litterN) +
                roundoffFactor * fabs(envi.minN) +
                roundoffFactor * fabs(envi.plantStorageN);
  }
}

void updateBalanceTrackerPreUpdate(void) {
  // Set the pre-update pool totals
  getMassTotals(&balanceTracker.preTotalC, &balanceTracker.preTotalN);
  getPoolRoundoff(&balanceTracker.prePoolRoundoffC,
                  &balanceTracker.prePoolRoundoffN);
}

void updateBalanceTrackerPostUpdate(void) {
  // Set the post-update pool totals
  getMassTotals(&balanceTracker.postTotalC, &balanceTracker.postTotalN);
  getPoolRoundoff(&balanceTracker.postPoolRoundoffC,
                  &balanceTracker.postPoolRoundoffN);

  // Calculate the system inputs and outputs
  // CARBON
  balanceTracker.inputsC = fluxes.photosynthesis +  // GPP
                           fluxes.eventInputC;  // agro event additions
  balanceTracker.outputsC = fluxes.rVeg + fluxes.rFineRoot +
                            fluxes.rCoarseRoot +  // R_a
                            fluxes.rSoil +  // R_h
                            fluxes.soilMethane +  // methane
                            fluxes.eventOutputC;  // agro event removals
  if (ctx.litterPool) {
    balanceTracker.outputsC += fluxes.rLitter + fluxes.litterMethane;
  }
  // Account for climate length
  balanceTracker.inputsC *= climate->length;
  balanceTracker.outputsC *= climate->length;

  // NITROGEN
  if (ctx.nitrogenCycle) {
    balanceTracker.inputsN = fluxes.nFixation + fluxes.eventInputN;
    balanceTracker.outputsN =
        fluxes.nLeaching + fluxes.nVolatilization + fluxes.eventOutputN;

    // Account for climate length
    balanceTracker.inputsN *= climate->length;
    balanceTracker.outputsN *= climate->length;
  }
}

void initBalanceTracker(void) {
  // Initialize all to zero
  // Pools
  balanceTracker.preTotalC = 0.0;
  balanceTracker.postTotalC = 0.0;
  balanceTracker.preTotalN = 0.0;
  balanceTracker.postTotalN = 0.0;
  balanceTracker.prePoolRoundoffC = 0.0;
  balanceTracker.postPoolRoundoffC = 0.0;
  balanceTracker.prePoolRoundoffN = 0.0;
  balanceTracker.postPoolRoundoffN = 0.0;

  // System I/O
  balanceTracker.inputsC = 0.0;
  balanceTracker.outputsC = 0.0;
  balanceTracker.inputsN = 0.0;
  balanceTracker.outputsN = 0.0;

  // Checks
  balanceTracker.deltaC = 0.0;
  balanceTracker.deltaN = 0.0;
  balanceTracker.roundingCorrectionC = 0.0;
  balanceTracker.roundingCorrectionN = 0.0;
}

int balanceResidualFailed(double residual, double tolerance) {
  return !isfinite(residual) || !isfinite(tolerance) || tolerance < 0.0 ||
         fabs(residual) > tolerance;
}

static double balanceRoundoffTolerance(double prePool, double postPool,
                                       double inputs, double outputs,
                                       double correction) {
  // Allow for rounding in the pool and flux sums and in the residual itself.
  return prePool + postPool + roundoffFactor * fabs(inputs) +
         roundoffFactor * fabs(outputs) + roundoffFactor * fabs(correction);
}

static void logBalanceFailure(const char *element, double residual,
                              double preTotal, double postTotal, double inputs,
                              double outputs, double correction,
                              double tolerance) {
  logInternalError("%s balance check failed: residual=%.17g (tolerance %g) at "
                   "year %d day %d time %.17g\n",
                   element, residual, tolerance, climate->year, climate->day,
                   climate->time);
  logInternalError("  %s pools: preTotal=%.17g postTotal=%.17g\n", element,
                   preTotal, postTotal);
  logInternalError("  %s system: inputs=%.17g outputs=%.17g "
                   "roundingCorrection=%.17g\n",
                   element, inputs, outputs, correction);
}

void checkBalance(void) {
  // CARBON
  // Pool delta
  double poolCDelta = balanceTracker.postTotalC - balanceTracker.preTotalC;
  // System delta
  double systemCDelta = balanceTracker.inputsC - balanceTracker.outputsC;
  balanceTracker.deltaC =
      poolCDelta - systemCDelta - balanceTracker.roundingCorrectionC;

  // NITROGEN
  // Pool delta
  double poolNDelta = balanceTracker.postTotalN - balanceTracker.preTotalN;
  // System delta
  double systemNDelta = balanceTracker.outputsN - balanceTracker.inputsN;
  balanceTracker.deltaN =
      poolNDelta + systemNDelta - balanceTracker.roundingCorrectionN;

  double carbonTolerance = balanceRoundoffTolerance(
      balanceTracker.prePoolRoundoffC, balanceTracker.postPoolRoundoffC,
      balanceTracker.inputsC, balanceTracker.outputsC,
      balanceTracker.roundingCorrectionC);
  double nitrogenTolerance = balanceRoundoffTolerance(
      balanceTracker.prePoolRoundoffN, balanceTracker.postPoolRoundoffN,
      balanceTracker.inputsN, balanceTracker.outputsN,
      balanceTracker.roundingCorrectionN);

  int err = 0;
  if (balanceResidualFailed(balanceTracker.deltaC, carbonTolerance)) {
    err = 1;
    logBalanceFailure("Carbon", balanceTracker.deltaC, balanceTracker.preTotalC,
                      balanceTracker.postTotalC, balanceTracker.inputsC,
                      balanceTracker.outputsC,
                      balanceTracker.roundingCorrectionC, carbonTolerance);
  } else {
    balanceTracker.deltaC = 0.0;
  }
  if (balanceResidualFailed(balanceTracker.deltaN, nitrogenTolerance)) {
    err = 1;
    logBalanceFailure("Nitrogen", balanceTracker.deltaN,
                      balanceTracker.preTotalN, balanceTracker.postTotalN,
                      balanceTracker.inputsN, balanceTracker.outputsN,
                      balanceTracker.roundingCorrectionN, nitrogenTolerance);
  } else {
    balanceTracker.deltaN = 0.0;
  }
  if (err) {
    logInternalError("Exiting\n");
    exit(EXIT_CODE_INTERNAL_ERROR);
  }
}
