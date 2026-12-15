#ifndef BALANCE_H
#define BALANCE_H

// Maximum negative stock value that may be rounded up to zero.
#define EPS 1e-8

typedef struct BalanceTrackerStruct {
  // Mass balance checks:
  //   X_t - X_(t-1) = inputs - outputs + rounding correction
  // within the floating-point tolerance.

  // Carbon balance
  double preTotalC;
  double postTotalC;
  double prePoolRoundoffC;
  double postPoolRoundoffC;
  double inputsC;
  double outputsC;

  // Nitrogen balance
  double preTotalN;
  double postTotalN;
  double prePoolRoundoffN;
  double postPoolRoundoffN;
  double inputsN;
  double outputsN;

  // Checks
  double deltaC;
  double deltaN;

  // Mass added by rounding small negative stocks up to zero.
  double roundingCorrectionC;
  double roundingCorrectionN;
} BalanceTracker;

// Global var
extern BalanceTracker balanceTracker;

void updateBalanceTrackerPreUpdate(void);

void updateBalanceTrackerPostUpdate(void);

void initBalanceTracker(void);

// Returns 1 if the residual or tolerance is invalid, or the residual is too
// big.
int balanceResidualFailed(double residual, double tolerance);

// Exits with EXIT_CODE_INTERNAL_ERROR if the carbon or nitrogen balance fails
void checkBalance(void);

#endif  // BALANCE_H
