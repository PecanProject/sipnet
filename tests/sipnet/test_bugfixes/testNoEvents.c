#include "utils/tUtils.h"

// Run one directory below the test suite, without the Russell management file.
#define RUSSELL "../../../smoke/russell_1/"
#define MODEL "../" SIPNET_CMD " --no-dump-config"

static int run(void) {
  if (copyFile(RUSSELL "sipnet.in", "sipnet.in") ||
      copyFile(RUSSELL "sipnet.param", "sipnet.param") ||
      copyFile(RUSSELL "sipnet.clim", "sipnet.clim")) {
    return 1;
  }

  if (runShell(MODEL " --no-events") != 0) {
    logTest("Run with --no-events failed\n");
    return 1;
  }
  if (access("events.out", F_OK) == 0) {
    logTest("Unexpected events.out with --no-events\n");
    return 1;
  }
  // One header followed by one output row per climate step.
  if (runShell("steps=$(wc -l < sipnet.clim) && "
               "test $(wc -l < sipnet.out) -eq $((steps + 1))")) {
    logTest("Missing or incomplete output with --no-events\n");
    return 1;
  }
  if (rename("sipnet.out", "disabled.out") != 0) {
    logTest("Could not save output from --no-events run\n");
    return 1;
  }

  // Calculated leaf transitions must still affect the model in both runs.
  if (runShell(MODEL " --events") != 0 ||
      !fileContains("events.out", "leafon") ||
      !fileContains("events.out", "leafoff")) {
    logTest("Expected calculated leaf-on and leaf-off in the control run\n");
    return 1;
  }
  return diffFiles("disabled.out", "sipnet.out");
}

int main(void) {
  char dir[] = "no-events-XXXXXX";
  if (!mkdtemp(dir) || chdir(dir) != 0) {
    logTest("Could not create or enter test directory\n");
    return 1;
  }

  int status = run();
  remove("sipnet.in");
  remove("sipnet.param");
  remove("sipnet.clim");
  remove("sipnet.out");
  remove("disabled.out");
  remove("events.out");
  if (chdir("..") != 0 || rmdir(dir) != 0) {
    logTest("Could not clean up %s\n", dir);
    return 1;
  }
  logTest("%s testNoEvents\n", status ? "FAILED" : "PASSED");
  return status;
}
