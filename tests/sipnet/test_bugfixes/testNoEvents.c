#include "utils/failureTracker.c"
#include "sipnet/sipnet.c"

int main(void) {
  initFailureTracking(0);
  initContext();
  ctx.events = 0;
  ctx.gdd = 0;

  // Calculated leaf changes must still run without an open event file.
  static ClimateNode step = {.year = 2024, .day = 100, .length = 1, .wspd = 1};
  climate = &step;
  meanNPP = newMeanTracker(0, MEAN_NPP_DAYS, MEAN_NPP_MAX_ENTRIES);
  envi.plantWoodC = 10;
  envi.coarseRootC = 10;
  envi.soilWater = 5;
  params.soilWHC = 10;
  params.psnTMax = 30;
  params.leafCSpWt = 50;
  params.cFracLeaf = 0.5;

  params.leafOnDay = 100;
  params.leafOffDay = 101;
  params.leafGrowth = 2;
  params.leafOnReallocFrac = 0.5;
  params.fracLeafFall = 0.5;

  updateState();
  near(fluxes.leafOnCreation, 2, "calculated leaf-on");
  near(envi.plantLeafC, 2, "leaf carbon after leaf-on");

  step.day++;
  updateState();
  near(fluxes.leafOffLitter, 1, "calculated leaf-off");
  near(envi.plantLeafC, 1, "leaf carbon after leaf-off");

  deallocateMeanTracker(meanNPP);
  freeContextMetadata();
  checkStatus("testNoEvents");
  return 0;
}
