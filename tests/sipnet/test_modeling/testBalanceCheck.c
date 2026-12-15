#include <float.h>
#include <math.h>
#include <stdbool.h>

#include "utils/tUtils.h"
#include "utils/exitHandler.c"
#include "sipnet/balance.h"
#include "sipnet/state.h"

void ensureNonNegativeStocks(void);
void updateMainPools(void);

// Unit tests for the pass/fail decision in checkBalance(). The tracker is set
// up so that the pool delta alone produces the requested residual, with the
// system inputs and outputs balancing each other.

typedef enum { CARBON, NITROGEN } Element;

static ClimateNode testClimate;

static void setResidual(Element element, double residual) {
  initBalanceTracker();
  if (element == CARBON) {
    balanceTracker.preTotalC = 0.0;
    balanceTracker.postTotalC = residual;
    balanceTracker.inputsC = 2.0;
    balanceTracker.outputsC = 2.0;
  } else {
    balanceTracker.preTotalN = 0.0;
    balanceTracker.postTotalN = residual;
    balanceTracker.inputsN = 2.0;
    balanceTracker.outputsN = 2.0;
  }
}

static const char *elementName(Element element) {
  return element == CARBON ? "carbon" : "nitrogen";
}

// Returns 0 if checkBalance() exits with EXIT_CODE_INTERNAL_ERROR
static int expectFatal(Element element, double residual, const char *label) {
  int jmp_rval;
  setResidual(element, residual);

  really_exit = 0;
  should_exit = 1;
  expected_code = EXIT_CODE_INTERNAL_ERROR;
  exit_result = 1;
  jmp_rval = setjmp(jump_env);
  if (!jmp_rval) {
    checkBalance();
  }
  test_assert(jmp_rval == 1);

  if (!exit_result) {
    logTest("FAIL: %s %s residual %.17g did not exit as expected\n",
            elementName(element), label, residual);
    return 1;
  }
  return 0;
}

// Returns 0 if checkBalance() continues and zeroes the residual
static int expectPass(Element element, double residual, const char *label) {
  int jmp_rval;
  setResidual(element, residual);

  really_exit = 0;
  should_exit = 0;
  exit_result = 1;
  jmp_rval = setjmp(jump_env);
  if (!jmp_rval) {
    checkBalance();
  }
  test_assert(jmp_rval == 0);

  double delta =
      element == CARBON ? balanceTracker.deltaC : balanceTracker.deltaN;
  if (!exit_result || delta != 0.0) {
    logTest("FAIL: %s %s residual %.17g should pass (delta %.17g)\n",
            elementName(element), label, residual, delta);
    return 1;
  }
  return 0;
}

static int testElement(Element element) {
  int status = 0;
  double tolerance = 8.0 * DBL_EPSILON * 4.0;
  double justBelow = nextafter(tolerance, 0.0);

  // The tolerance scales with the magnitudes entering the balance calculation.
  status |= expectPass(element, 0.0, "zero");
  status |= expectPass(element, justBelow, "just-below-tolerance positive");
  status |= expectPass(element, -justBelow, "just-below-tolerance negative");
  status |= expectFatal(element, 2.0 * tolerance, "above-tolerance positive");
  status |= expectFatal(element, -2.0 * tolerance, "above-tolerance negative");
  status |= expectFatal(element, 1e-3, "large positive");
  status |= expectFatal(element, -1e-3, "large negative");

  // Nonfinite residuals
  status |= expectFatal(element, NAN, "NaN");
  status |= expectFatal(element, INFINITY, "+infinity");
  status |= expectFatal(element, -INFINITY, "-infinity");

  return status;
}

static int testResidualPredicate(void) {
  int status = 0;
  double tolerance = 1e-12;
  double justBelow = nextafter(tolerance, 0.0);

  status |= balanceResidualFailed(0.0, tolerance) != 0;
  status |= balanceResidualFailed(-0.0, tolerance) != 0;
  status |= balanceResidualFailed(justBelow, tolerance) != 0;
  status |= balanceResidualFailed(-justBelow, tolerance) != 0;
  status |= balanceResidualFailed(2.0 * tolerance, tolerance) != 1;
  status |= balanceResidualFailed(-2.0 * tolerance, tolerance) != 1;
  status |= balanceResidualFailed(NAN, tolerance) != 1;
  status |= balanceResidualFailed(INFINITY, tolerance) != 1;
  status |= balanceResidualFailed(-INFINITY, tolerance) != 1;
  status |= balanceResidualFailed(0.0, NAN) != 1;
  status |= balanceResidualFailed(0.0, INFINITY) != 1;
  status |= balanceResidualFailed(0.0, -1.0) != 1;

  if (status) {
    logTest("FAIL: balanceResidualFailed() returned an unexpected result\n");
  }
  return status;
}

// A realistic balanced step: inputs - outputs exactly matches the pool change
static int testBalancedStep(void) {
  int jmp_rval;
  initBalanceTracker();
  balanceTracker.preTotalC = 1000.0;
  balanceTracker.postTotalC = 1006.0;
  balanceTracker.inputsC = 10.0;
  balanceTracker.outputsC = 4.0;
  balanceTracker.preTotalN = 50.0;
  balanceTracker.postTotalN = 50.25;
  balanceTracker.inputsN = 1.75;
  balanceTracker.outputsN = 1.5;

  really_exit = 0;
  should_exit = 0;
  exit_result = 1;
  jmp_rval = setjmp(jump_env);
  if (!jmp_rval) {
    checkBalance();
  }
  test_assert(jmp_rval == 0);

  if (!exit_result) {
    logTest("FAIL: balanced step exited unexpectedly\n");
    return 1;
  }
  return 0;
}

// Rounding-sized negative stocks are explicitly accounted for in the balance.
static int testStockCorrections(void) {
  int jmp_rval;
  initBalanceTracker();
  ctx.nitrogenCycle = true;
  ctx.litterPool = true;
  params.leafCN = 0.01;
  params.woodCN = 100.0;
  params.fineRootCN = 40.0;
  climate->length = 2.0;
  envi = (Envi){0};
  fluxes = (Fluxes){0};

  envi.plantWoodC = -EPS;
  envi.plantLeafC = -0.5 * EPS;
  envi.fineRootC = -0.25 * EPS;
  envi.coarseRootC = -0.75 * EPS;
  envi.soilC = -0.5 * EPS;
  envi.litterC = -0.25 * EPS;
  envi.soilWater = -0.5 * EPS;
  envi.soilOrgN = -0.5 * EPS;
  envi.litterN = -0.75 * EPS;
  envi.minN = -0.25 * EPS;
  envi.plantStorageN = -EPS;

  updateBalanceTrackerPreUpdate();
  ensureNonNegativeStocks();
  updateBalanceTrackerPostUpdate();

  really_exit = 0;
  should_exit = 0;
  exit_result = 1;
  jmp_rval = setjmp(jump_env);
  if (!jmp_rval) {
    checkBalance();
  }
  test_assert(jmp_rval == 0);

  if (!exit_result) {
    logTest("FAIL: nitrogen stock correction exited unexpectedly\n");
    return 1;
  }
  double expectedCarbonCorrection = 3.25 * EPS;
  if (fabs(balanceTracker.roundingCorrectionC - expectedCarbonCorrection) >
      1e-20) {
    logTest("FAIL: carbon rounding correction %.17g, expected %.17g\n",
            balanceTracker.roundingCorrectionC, expectedCarbonCorrection);
    return 1;
  }
  double expectedNitrogenCorrection =
      1.75 * EPS / params.woodCN + 0.5 * EPS / params.leafCN +
      0.25 * EPS / params.fineRootCN + 2.5 * EPS;
  if (fabs(balanceTracker.roundingCorrectionN - expectedNitrogenCorrection) >
      1e-20) {
    logTest("FAIL: nitrogen rounding correction %.17g, expected %.17g\n",
            balanceTracker.roundingCorrectionN, expectedNitrogenCorrection);
    return 1;
  }
  // A real error must not be hidden by the magnitude of the correction.
  for (int element = CARBON; element <= NITROGEN; ++element) {
    for (int sign = -1; sign <= 1; sign += 2) {
      double *post = element == CARBON ? &balanceTracker.postTotalC
                                       : &balanceTracker.postTotalN;
      double original = *post;
      *post += sign * 0.1 * EPS;
      should_exit = 1;
      expected_code = EXIT_CODE_INTERNAL_ERROR;
      exit_result = 1;
      jmp_rval = setjmp(jump_env);
      if (!jmp_rval) {
        checkBalance();
      }
      *post = original;
      if (jmp_rval != 1 || !exit_result) {
        logTest("FAIL: correction masked a %s imbalance\n",
                elementName(element));
        return 1;
      }
    }
  }
  updateBalanceTrackerPreUpdate();
  ensureNonNegativeStocks();
  updateBalanceTrackerPostUpdate();
  if (balanceTracker.roundingCorrectionC != 0.0 ||
      balanceTracker.roundingCorrectionN != 0.0) {
    logTest("FAIL: rounding corrections persisted into the next step\n");
    return 1;
  }
  balanceTracker.postTotalN += 0.1 * EPS;
  should_exit = 1;
  expected_code = EXIT_CODE_INTERNAL_ERROR;
  exit_result = 1;
  jmp_rval = setjmp(jump_env);
  if (!jmp_rval) {
    checkBalance();
  }
  if (jmp_rval != 1 || !exit_result) {
    logTest("FAIL: previous step's correction masked a nitrogen imbalance\n");
    return 1;
  }
  climate->length = 1.0;
  return 0;
}

static int testDisabledPools(void) {
  initBalanceTracker();
  ctx.nitrogenCycle = false;
  ctx.litterPool = false;
  envi = (Envi){0};
  envi.plantLeafC = -0.5 * EPS;
  envi.litterC = -0.25 * EPS;
  envi.minN = -0.25 * EPS;
  params.leafCN = 0.0;

  updateBalanceTrackerPreUpdate();
  ensureNonNegativeStocks();
  updateBalanceTrackerPostUpdate();

  if (balanceTracker.roundingCorrectionC != 0.5 * EPS ||
      balanceTracker.roundingCorrectionN != 0.0 ||
      envi.litterC != -0.25 * EPS || envi.minN != 0.0) {
    logTest("FAIL: disabled pools affected rounding corrections\n");
    return 1;
  }
  really_exit = 0;
  should_exit = 0;
  exit_result = 1;
  int jmp_rval = setjmp(jump_env);
  if (!jmp_rval) {
    checkBalance();
  }
  if (jmp_rval != 0 || !exit_result) {
    logTest("FAIL: carbon-only stock correction exited unexpectedly\n");
    return 1;
  }
  return 0;
}

static int testCancellingPools(void) {
  initBalanceTracker();
  ctx.nitrogenCycle = false;
  ctx.litterPool = false;
  envi = (Envi){0};
  fluxes = (Fluxes){0};
  climate->length = 1.0;
  envi.plantWoodC = 1000.0;
  envi.plantCAccountingDelta = -999.0;
  envi.plantLeafC = 0.1;
  envi.fineRootC = 0.1;
  envi.soilC = 0.1;
  fluxes.rVeg = 0.1;

  updateBalanceTrackerPreUpdate();
  updateMainPools();
  updateBalanceTrackerPostUpdate();

  double residual = balanceTracker.postTotalC - balanceTracker.preTotalC +
                    balanceTracker.outputsC;
  double oldTolerance = 8.0 * DBL_EPSILON *
                        (fabs(balanceTracker.preTotalC) +
                         fabs(balanceTracker.postTotalC) +
                         fabs(balanceTracker.outputsC));
  if (fabs(residual) <= oldTolerance) {
    logTest("FAIL: cancelling pools did not reproduce the roundoff failure\n");
    return 1;
  }

  really_exit = 0;
  should_exit = 0;
  exit_result = 1;
  int jmp_rval = setjmp(jump_env);
  if (!jmp_rval) {
    checkBalance();
  }
  if (jmp_rval != 0 || !exit_result) {
    logTest("FAIL: cancelling carbon pools caused a balance failure\n");
    return 1;
  }

  balanceTracker.postTotalC += 1e-6;
  should_exit = 1;
  expected_code = EXIT_CODE_INTERNAL_ERROR;
  exit_result = 1;
  jmp_rval = setjmp(jump_env);
  if (!jmp_rval) {
    checkBalance();
  }
  if (jmp_rval != 1 || !exit_result) {
    logTest("FAIL: cancelling carbon pools masked an imbalance\n");
    return 1;
  }
  return 0;
}

int run(void) {
  int status = 0;

  testClimate.year = 2024;
  testClimate.day = 100;
  testClimate.time = 12.0;
  testClimate.length = 1.0;
  climate = &testClimate;

  status |= testResidualPredicate();
  status |= testElement(CARBON);
  status |= testElement(NITROGEN);
  status |= testBalancedStep();
  status |= testStockCorrections();
  status |= testDisabledPools();
  status |= testCancellingPools();

  climate = NULL;
  return status;
}

int main(void) {
  int status;

  logTest("Starting testBalanceCheck:run()\n");
  status = run();

  really_exit = 1;
  if (status) {
    logTest("FAILED testBalanceCheck with status %d\n", status);
    // The exit() stub calls _exit(), which does not flush stdout
    fflush(stdout);
    exit(status);
  }

  logTest("PASSED testBalanceCheck\n");
}
