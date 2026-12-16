#include "utils/tUtils.h"
#include "sipnet/events.c"
#include "sipnet/sipnet.c"

#define TEST_EPS 1e-8

// For help with debugging failures
#define DEBUG_C 0
#define DEBUG_N 0
#define DEBUG_W 0
#define DO_OUTPUT 0
#define OUTPUT_FILE "balance.out"

#if DO_OUTPUT
FILE *out;
#endif

// NOTE: this is much more of a regression test than a proper unit test, but so
// be it. This will hopefully be useful for debugging balance issues once
// complete.

void reset(void) { setupModel(); }

void setupTests(ModelParams **modelParamsPtr) {
  // Set up the context
  initContext();
  ctx.litterPool = 1;
  ctx.nitrogenCycle = 1;
  ctx.gdd = 0;
  ctx.waterHResp = 1;
  ctx.anaerobic = 1;

  initModel(modelParamsPtr, "balance.param", "balance.clim");
  initEvents("", "events.out", ctx.printHeader);
  reset();
#if DO_OUTPUT
  out = openFile(OUTPUT_FILE, "w");
  outputHeader(out);
#endif
}

void dumpState(void);

void step(void) {
  updateState();
#if DO_OUTPUT
  outputState(out, climate->year, climate->day, climate->time);
#endif
  dumpState();
}

int checkCarbon(void) {
  // Make sure we didn't forget to update context, in case dependencies changed
  validateContext();

  int status = 0;
  if (fabs(balanceTracker.deltaC) > TEST_EPS) {
    status = 1;
    logTest("carbon balance check delta %8.5f (Y %d D %d T %4.2f)\n",
            balanceTracker.deltaC, climate->year, climate->day, climate->time);
  }
  return status;
}

int checkNitrogen(void) {
  // Make sure we didn't forget to update context, in case dependencies changed
  validateContext();

  int status = 0;
  if (fabs(balanceTracker.deltaN) > TEST_EPS) {
    status = 1;
    logTest("nitrogen balance check delta %8.5f (Y %d D %d T %4.2f)\n",
            balanceTracker.deltaN, climate->year, climate->day, climate->time);
  }
  return status;
}

int checkWater(void) {
  validateContext();

  int status = 0;
  if (balanceResidualFailed(balanceTracker.deltaWater)) {
    status = 1;
    logTest("water balance check delta %8.5f (Y %d D %d T %4.2f)\n",
            balanceTracker.deltaWater, climate->year, climate->day,
            climate->time);
  }
  return status;
}

int testTraceSnow(void) {
  // A small snowfall must balance even though the snowpack is then cleared.
  envi.snow = 0.0;
  fluxes = (Fluxes){0};
  fluxes.snowFall = 0.5 * TINY / climate->length;
  updatePoolsAndBalance();

  if (envi.snow != 0.0 || balanceTracker.deltaWater != 0.0) {
    logTest("Unexpected trace snow %g or water residual %g\n", envi.snow,
            balanceTracker.deltaWater);
    return 1;
  }
  return 0;
}

int testBalanceSimple(void) {
  logTest("Starting testBalanceSimple()\n");
  int status = 0;

  // One-step test
  step();

  status |= checkCarbon();
  status |= checkNitrogen();
  status |= checkWater();

  return status;
}

int testBalanceLeaf(void) {
  logTest("Starting testBalanceLeaf()\n");
  int status = 0;

  // Run the whole climate file (5 days), which includes a leaf-on event and a
  // leaf-off event
  while (climate != NULL) {
    step();

    status |= checkCarbon();
    status |= checkNitrogen();
    status |= checkWater();

    climate = climate->nextClim;
  }

  return status;
}

int testBalanceLeafNegativeLeafOnN(void) {
  logTest("Starting testBalanceLeafNegativeLeafOnN()\n");
  int status = 0;
  ClimateNode *originalClimate = climate;
  double originalLeafCN = params.leafCN;
  double originalWoodCN = params.woodCN;

  params.leafCN = 20.0;
  params.woodCN = 10.0;

  while (climate != NULL) {
    step();

    status |= checkCarbon();
    status |= checkNitrogen();
    status |= checkWater();

    climate = climate->nextClim;
  }

  climate = originalClimate;
  params.leafCN = originalLeafCN;
  params.woodCN = originalWoodCN;
  return status;
}

int testBalanceLeafEvents(void) {
  logTest("Starting testBalanceLeafEvents()\n");
  int status = 0;

  // Run the whole climate file (5 days), which includes model-based leaf-on
  // and leaf-off events (days 47 and 49), PLUS event-file-based
  // leaf-on/leaf-off events on different days to test that event-based leaf
  // fluxes maintain carbon and nitrogen balance
  while (climate != NULL) {
    step();

    status |= checkCarbon();
    status |= checkNitrogen();
    status |= checkWater();

    climate = climate->nextClim;
  }

  return status;
}

int testBalanceNoLitterPool(void) {
  logTest("Starting testBalanceNoLitterPool()\n");
  int status = 0;
  ctx.litterPool = 0;
  ctx.nitrogenCycle = 0;  // requires litter-pool

  // Run the whole climate file (5 days)
  while (climate != NULL) {
    step();

    status |= checkCarbon();
    // No nitrogen with no litter pool, but this is a good check that we
    // aren't mishandling the case
    status |= checkNitrogen();
    status |= checkWater();

    climate = climate->nextClim;
  }

  return status;
}

int run(void) {
  int status = 0;

  ModelParams *modelParams;
  setupTests(&modelParams);

  status |= testTraceSnow();
  reset();

  status |= testBalanceSimple();
  reset();

  status |= testBalanceLeaf();
  reset();

  status |= testBalanceLeafNegativeLeafOnN();
  reset();

  status |= testBalanceNoLitterPool();
  reset();

  // Re-initialize events with leaf on/off events for the next test
  params.leafOffDay = 0;
  params.leafOnDay = 0;
  closeEventOutFile();
  initEvents("events_leaf.in", "events.out", 0);
  setupEvents();
  status |= testBalanceLeafEvents();
  reset();

  return status;
}

int main(void) {
  int status;

  logTest("Starting testBalance:run()\n");
  status = run();
#if DO_OUTPUT
  fclose(out);
#endif

  if (status) {
    logTest("FAILED testBalance with status %d\n", status);
    exit(status);
  }

  logTest("PASSED testBalance\n");
}

void dumpState(void) {
#if DEBUG_C | DEBUG_N
  double len = climate->length;
#endif
#if DEBUG_C
  logTest("preC %10.6f postC %10.6f inC %10.6f outC %10.6f pDelta %10.6f "
          "sDelta %10.6f delta %10.6f\n",
          balanceTracker.preTotalC, balanceTracker.postTotalC,
          balanceTracker.inputsC, balanceTracker.outputsC,
          balanceTracker.postTotalC - balanceTracker.preTotalC,
          balanceTracker.inputsC - balanceTracker.outputsC,
          balanceTracker.deltaC);
  logTest("  C:        wood %10.6f leaf %10.6f fine %10.6f coarse %10.6f "
          "soil %10.6f litter %10.6f\n",
          envi.plantWoodC, envi.plantLeafC, envi.fineRootC, envi.coarseRootC,
          envi.soilC, envi.litterC);
  logTest("  creation: wood %10.6f leaf %10.6f fine %10.6f coarse %10.6f\n",
          fluxes.woodCreation * len, fluxes.leafCreation * len,
          fluxes.fineRootCreation * len, fluxes.coarseRootCreation * len);
  logTest("  loss:     wood %10.6f leaf %10.6f fine %10.6f coarse %10.6f\n",
          fluxes.woodLitter * len, fluxes.leafLitter * len,
          fluxes.fineRootLoss * len, fluxes.coarseRootLoss * len);
#endif
#if DEBUG_N
  logTest("preN %10.6f postN %10.6f inN %10.6f outN %10.6f pDelta %10.6f "
          "sDelta %10.6f delta %10.6f\n",
          balanceTracker.preTotalN, balanceTracker.postTotalN,
          balanceTracker.inputsN, balanceTracker.outputsN,
          balanceTracker.postTotalN - balanceTracker.preTotalN,
          balanceTracker.inputsN - balanceTracker.outputsN,
          balanceTracker.deltaN);
  logTest("  N:        wood %10.6f leaf %10.6f fine %10.6f coarse %10.6f "
          "soil %10.6f litter %10.6f min %10.6f\n",
          envi.plantWoodC / params.woodCN, envi.plantLeafC / params.leafCN,
          envi.fineRootC / params.fineRootCN, envi.coarseRootC / params.woodCN,
          envi.soilOrgN, envi.litterN, envi.minN);
  logTest("  creation: wood %10.6f leaf %10.6f fine %10.6f coarse %10.6f\n",
          fluxes.woodCreation * len / params.woodCN,
          fluxes.leafCreation * len / params.leafCN,
          fluxes.fineRootCreation * len / params.fineRootCN,
          fluxes.coarseRootCreation * len / params.woodCN);
  logTest("  loss:     wood %10.6f leaf %10.6f fine %10.6f coarse %10.6f\n",
          fluxes.woodLitter * len / params.woodCN,
          fluxes.leafLitter * len / params.leafCN,
          fluxes.fineRootLoss * len / params.fineRootCN,
          fluxes.coarseRootLoss * len / params.woodCN);
#endif
#if DEBUG_W
  logTest("preW %10.6f postW %10.6f inW %10.6f outW %10.6f pDelta %10.6f "
          "sDelta %10.6f delta %10.6f\n",
          balanceTracker.preTotalWater, balanceTracker.postTotalWater,
          balanceTracker.inputsWater, balanceTracker.outputsWater,
          balanceTracker.postTotalWater - balanceTracker.preTotalWater,
          balanceTracker.inputsWater - balanceTracker.outputsWater,
          balanceTracker.deltaWater);
  logTest("  W:        soil %10.6f snow %10.6f\n", envi.soilWater, envi.snow);
#endif
}
