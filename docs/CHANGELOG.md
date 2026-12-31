# Change Log

All notable changes are kept in this file. 
All changes made should be added to the section called `Unreleased`. 
Once a new release is made this file will be updated to create a new `Unreleased` section for the next release.

For more information about this file see also [Keep a Changelog](http://keepachangelog.com/) .

<!-- 
sections to include in release notes:

## [Unreleased]

### Added

### Fixed

- Prevent zero carbon transfers from producing non-finite nitrogen fluxes when
  litter or soil carbon pools are empty.

### Changed

### Removed

-->

## [Unreleased]

### Added

- Model-level nitrogen limitation tests covering coincident harvest, leaf, and
  fertilizer events, NPP signs, nitrogen availability, and flooding. (#415)
- Re-enabled the `russell_4` smoke test with Russell Ranch Century Experiment
  inputs (2000–2003), running with events, litter pool, anaerobic, and
  nitrogen cycle on. (#290)

### Fixed
- Reject agronomic events after the final climate date instead of silently skipping them. (#440)
- Reject configuration keys longer than 255 alphanumeric characters before
  overflowing the normalization buffer. (#439)
- Reject empty or oversized effective `FILE_PREFIX` values before constructing
  filenames, preserving command-line overrides and legacy aliases. (#437)
- Validate all input event records for calculated-phenology conflicts and
  same-day planting/harvest, resetting daily checks when leaf events start a new
  date. (#431)
- Report missed agronomic events immediately across year boundaries instead of silently blocking later events. (#428)
- Return a non-zero exit status from the unit test runner when a test fails or is missing. (#433)
- Report restart checkpoint write or close failures and exit with file write error status 11, including in quiet mode. (#427)
- Restore format specifiers for stock value in `ensureNonNegative()` error logging to align arguments and prevent undefined behavior. (#406)
- Terminating harvest events will now remove all biomass at end of time step, instead of allowing small amounts to remain in the plant pools due to growth in that step. (#400)
- Leaf-off mechanics refined to ensure that leaf-off events do not remove more leaf carbon than is available in the leaf pool. (#400)

- Require strictly positive leaf, wood, and fine-root NPP allocations during model setup and allow a zero coarse-root remainder (#405, PR #445).
- Reject nonfinite supplied model parameters and NPP allocation inputs (#405).

### Changed
- SIPNET will now error instead of warning when an environment pool goes negative. This is a change from previous behavior where SIPNET would log a warning and continue running. (#398)
- SIPNET now errors and exits when a mass balance check failure occurs, instead of logging a warning and continuing (#414)
- Removed the stock clamping adjustment from the mass balance check (#425)

### Removed

## **SIPNET [2.2.0] - "Carbon and Nitrogen in Sync"**

### Added

- `sipnet-view` tool for visualizing SIPNET output files (#317)
- `leafon` and `leafoff` events for tracking phenological transitions (#326)
- `leafon` limited by available carbon and nitrogen; N storage pool; N resorption on `leafoff` (#337)
- New required parameter `leafOnReallocFrac` to control how much of wood and coarse root carbon is reallocated to leaves on `leafon` (#337)
- New required nitrogen-cycle parameters `plantStorageNInit` and `leafNResorptionFrac` (#337)
- `carbonSaturation` cli option and calculation of soil and litter carbon pools that observes soil carbon saturating behavior (#301)
- New `--debug-log` CLI option to enable debug logging (#352)
- Ability to create derived columns in `sipnet-view` (#355)
- New `sipnet-debug-view` tool for visualizing SIPNET debug output files (#359)
- Plant mortality check with transfer of remaining carbon and nitrogen to litter and soil pools and a `plantdeath` record in `events.out` (#359)
- Guard against negative mineral N due to volatilization and/or leaching (#375)
- `lai` as an output column in `sipnet.out` (#394)
### Fixed

- Preserve nitrogen balance during leaf-on when leaf C:N exceeds wood C:N (#381)

### Changed

- Renamed the CLI option `--file-name` to `--file-prefix` for clarity while keeping `--file-name` as a backward-compatible alias (#320)
- Values in `events.out` changed to pool deltas rather than flux amounts (#349)
- Updated handling of carbon NPP accounting (#359, #368)

### Removed

- Schema version from restart checkpoint format; model version is sufficient (#341)
- Resorbed nitrogen from leaf-off events in events.out (this value can be calculated from leaf-off carbon and parameters) (#368)

## **SIPNET [2.1.0] - "Nitrogen Cycle, Methane, and Restart"**

### Added

- Configurable events prefix for `<prefix>.in` / `<prefix>.out`
- Support for tillage events (#158)
- `woodCreation` as output (#161)
- Soil mineral pool (#171)
- `nitrogen-cycle` cli option (#171)
- Nitrogen effects of fertilization (#173)
- `logAppend` logging function (#173)
- Nitrogen volatilization (#176)
- Nitrogen leaching (#178)
- Build and release binaries for macOS and Windows on release (in addition to existing Linux builds) (#179)
- Soil and litter organic N pools and fluxes (#195, #199)
- Organic N handling for fertilization and soil dynamics (#199)
- Dynamic C:N for soil and litter (#214)
- Updates for soil and litter respiration (tillage and C:N effects) (#214)
- Carbon and nitrogen mass balance checks (#248, #282)
- Event tracking for leaf-on and leaf-off phenological transitions (#248)
- Split wood carbon pool into `plantWoodC` and `plantWoodCStorageDelta` to track NPP storage lag (#248)
- New moisture dependency function option for soil respiration, controlled by the `anaerobic` cli option (#259)
- New moisture dependency functions for N volatilization, methane (#259)
- Nitrogen demand, fixation flux, and uptake flux (#265)
- Methane production, controlled by the new `anaerobic` cli option (#260, #269)
- Nitrogen support for harvest and fertilization events (#270)
- MVP restart checkpoints for segmented runs (`RESTART_IN` / `RESTART_OUT`) (#276)
- Nitrogen limitation support (#298)
- `flooding` cli option and `waterDrainFrac` parameter added (#307, #315)

### Fixed

- Out of order error message for events (#166)
- `woodCreation` was being double counted; note that this change will likely require recalibration of SIPNET params (#208, #248)

### Changed

- Reduced many `logWarning` messages to `logInfo` (#302)

### Removed

- `microbes` option and functionality (#257)
- 'Notes' line at top of `sipnet.out` header (#267)

## **SIPNET [2.0.0] - "SIPNET Overhaul"**

### Added

- Irrigation events (#26)
- Changelog (#33)
- Model structure and parameter documentation (#42)
- Build docs and push to gh-pages (#41)
- Add documentation website (pecanproject.github.io/sipnet) with automated builds (#53)
- Handle planting & harvest events(#55)
- events.out file for agronomic event handling (#57)
- Utility `tools/trim_first_chars.sh` to trim the first n characters from every row in a file, useful for updating old input files to remove location column
- Expanded smoke test cases to better cover SIPNET modeling options (#109, #114)
- Converted all compile-time switches not removed or hard-coded to be on into switches to run-time options (#114)
- Added extensive documentation in code listing the source(s) that the code implements (#135)
- Added python tool for comparing smoke test results with expected values (#142)

### Fixed

- Fixed OOM issue when reading bad data (#38, #45)
- Event order checks no longer only compare to first record (#74, #77)
- Fixed long-standing bug wherein microbePulseEff was not set to 0 when MICROBES was off (#114)
- Fixed long-standing bug with missing rSoil flux calc when LITTER_POOL is on (#139)
- Fixed long-standing bug with missing frozen soil check in soilBreakdown when LITTER_POOL is on (#140)

### Changed

- Reorganized codebase (#34, #37)
- Document & combine `calclighteff` functions (#35)
- Deprecated: "RUNTYPE" is obsolete. Will be silently ignored if set to 'standard' or error if set to anything else. Runs in 'standard' mode by default.
- Deprecated: "LOCATION" is obsolete. Will be ignored with warning. (#92)
- Deprecated: All columns in *.param except for name and value. Will be ignored with warning. (#92)
- Deprecated: location and soilWetness columns in input climate files. If both are present, will be ignored with warning. (#92, #127)
- Changed: sipnet.out columns will be zero when relevant modes are off (e.g., litter, microbes) (#143)
- Changed: reorganized code in sipnet to better model fluxes-then-pool-updates flow (#154)
- Changed: sipnet.out format; it no longer has loc, litterWater or fPAR columns (#155)

### Removed

- Removed many experimental sites, data, and executable code as part of reorg (#34, #37)
- Removed obsolete run types senstest and montecarlo and associated code (#69, #76)
- Removed obsolete estimate program and associated code (#70, #82)
- Removed multi-site support; in particular, output files no longer have a location column (#92)
- Removed or hard-codes 'on' many compile time switches (#114)
- Removed `SOIL_QUALITY` mode (#125)
- Removed `soilWetness` mode (#127)
- Removed obsolete model params; sipnet now warns on unknown params in the params file (#124)

## **SIPNET [1.3.0] - "Event Handler"**

v1.3.0 represents the initial development of support for agricultural management events.

### Added 

- Introduced Event Handler infrastructure #23
- Add testing infrastructure.

### Changed

- Code cleanup (including comment standardization and spelling corrections).
- Update Doxyfile
- Add `make help`.

## **SIPNET [1.2.1] - "Add LICENSE and minor fixes"**

### Added

- Add BSD 3-Clause LICENSE file.
- Migrate documentation from Word to Markdown.

### Fixed

- Minor fixes prior to agricultural management implementation.
- Bug fix for output formatting (identified by @Qianyuxuan).

## **SIPNET [1.2.0] - "fAPAR assimilation"**

### Added

- Modify fAPAR calculation to enable assimilation of MODIS satellite-derived fAPAR.

### Publications

Zobitz, J.M., David J.P. Moore, Tristan Quaife, Bobby H. Braswell, Andrew Bergeson, Jeremy A. Anthony, and Russell K. Monson. 2014. “Joint Data Assimilation of Satellite Reflectance and Net Ecosystem Exchange Data Constrains Ecosystem Carbon Fluxes at a High-Elevation Subalpine Forest.” Agricultural and Forest Meteorology 195–196 (September):73–88. https://doi.org/10.1016/j.agrformet.2014.04.011.

## **SIPNET [1.1.0] - "Roots and Microbes"**

**Moore et al. (2008)**

- Support joint CO2 and H2O assimilation.

**Zobitz et al. (2008)**

- Add process-based soil respiration with microbes "soil quality model".
- Add fine and coarse root pools.
- Compare different model structures (base, soil quality, and roots).
- Calculate Transpiration using Ball Berry, initial implementation of and Penman-Monteith

### Publications

Moore, David J.P., Jia Hu, William J. Sacks, David S. Schimel, and Russell K. Monson. 2008. “Estimating Transpiration and the Sensitivity of Carbon Uptake to Water Availability in a Subalpine Forest Using a Simple Ecosystem Process Model Informed by Measured Net CO2 and H2O Fluxes.” Agricultural and Forest Meteorology 148 (10): 1467–77. https://doi.org/10.1016/j.agrformet.2008.04.013.

Zobitz, J. M., D. J. P. Moore, W. J. Sacks, R. K. Monson, D. R. Bowling, and D. S. Schimel. 2008. “Integration of Process-Based Soil Respiration Models with Whole-Ecosystem CO2 Measurements.” Ecosystems 11 (2): 250–69. https://doi.org/10.1007/s10021-007-9120-1.

## **SIPNET [1.0.0] - "SIPNET First Release"**

The first release of SIPNET reflected a series of improvements over the original SIPNET model (Braswell et al., 2005).
The model was developed by Bill Sacks and Dave Moore, with contributions from John Zobitz. The model was parameterized using data from the Harvard Forest flux tower using MCMC (Sacks et al., 2006).
The model was designed to simulate the carbon and water cycles of a forest ecosystem at half-daily time steps.


**Braswell et al. (2005)**

- Initial version of SIPNET.
- Half-daily time step with two vegetation carbon pools and one soil pool.
- MCMC parameter fitting with observations from Harvard forest flux tower.

**Sacks et al. (2006)**

- More complex water routine incorporating evaporation and snow pack.
- Evergreen leaf phenology.

**Sacks et al. (2007): "Better Respiration"**

- Shut down photosynthesis and foliar respiration when soil temperature < threshold.
- Partition autotrophic and heterotrophic respiration.

### Publications

Braswell, Bobby H., William J. Sacks, Ernst Linder, and David S. Schimel. 2005. “Estimating Diurnal to Annual Ecosystem Parameters by Synthesis of a Carbon Flux Model with Eddy Covariance Net Ecosystem Exchange Observations.” Global Change Biology 11 (2): 335–55. https://doi.org/10.1111/j.1365-2486.2005.00897.x.

Sacks, William J., David S. Schimel, and Russell K. Monson. 2007. “Coupling between Carbon Cycling and Climate in a High-Elevation, Subalpine Forest: A Model-Data Fusion Analysis.” Oecologia 151 (1): 54–68. https://doi.org/10.1007/s00442-006-0565-2.

Sacks, William J., David S. Schimel, Russell K. Monson, and Bobby H. Braswell. 2006. “Model‐data Synthesis of Diurnal and Seasonal CO2 Fluxes at Niwot Ridge, Colorado.” Global Change Biology 12 (2): 240–59. https://doi.org/10.1111/j.1365-2486.2005.01059.x.

### Changed
- Renamed n2oFlux output column to n2o and converted from flux (rate) to timestep-integrated amount.

[Unreleased]: https://github.com/PecanProject/sipnet/compare/v2.1.0...HEAD
[2.2.0]: `https://github.com/PecanProject/sipnet/compare/v2.1.0...v2.2.0`
[2.1.0]: https://github.com/PecanProject/sipnet/compare/v2.0.0...v2.1.0
[2.0.0]: https://github.com/PecanProject/sipnet/compare/v1.3.0...v2.0.0
[1.3.0]: https://github.com/PecanProject/sipnet/compare/v1.2.1...v1.3.0
[1.2.1]: https://github.com/PecanProject/sipnet/compare/v1.2.0...v1.2.1
[1.2.0]: https://github.com/PecanProject/sipnet/compare/v1.1.0...v1.2.0
[1.1.0]: https://github.com/PecanProject/sipnet/compare/v1.0.0...v1.1.0
[1.0.0]: https://github.com/PecanProject/sipnet/releases/tag/v1.0.0
