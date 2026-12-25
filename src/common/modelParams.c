#include "modelParams.h"

#include <stdlib.h>
#include <math.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "exitCodes.h"
#include "logging.h"
#include "util.h"

// Private/helper functions: not defined in modelParams.h

// return 1 if all maxParams parameters have been initialized, 0 if not
int allParamsInitialized(ModelParams *ModelParams) {
  if (ModelParams->numParams == ModelParams->maxParams) {
    // all parameters have been initialized
    return 1;
  }

  return 0;
}

// Set array[0..length-1] to all be equal to value
void setAll(double *array, int length, double value) {
  int i;

  for (i = 0; i < length; i++) {
    array[i] = value;
  }
}

// Checks to make sure that all parameters with isRequired=true have been read
// If not, kills program
// Writes out names of all parameters that weren't read (even if not required)
// Also prints out a list of obsolete params that were read
void checkAllRead(ModelParams *ModelParams) {
  int i, okay, missingOptParam = 0;
  OneModelParam *param;

  okay = 1;  // so far so good
  for (i = 0; i < ModelParams->numParams; i++) {
    param = &(ModelParams->params[i]);
    if (!param->isRead) {
      if (param->isRequired) {  // should have been read but wasn't!
        okay = 0;
        logError("Did not find required parameter %s\n", param->name);
      } else {
        missingOptParam = 1;
      }
    }
  }

  // Inform if any optional params are not in the file; not an error, just a
  // note, and just one line instead of one for each
  if ((missingOptParam) && (!ctx.quiet)) {
    logInfo("optional params not specified in input file:");
    for (i = 0; i < ModelParams->numParams; i++) {
      param = &(ModelParams->params[i]);
      if ((!param->isRead) && (param->isRequired == 0)) {
        logAppend(" %s", param->name);
      }
    }
    logAppend("\n");
  }

  if (!okay) {
    logError("Some required parameters were not read from file\n");
    exit(EXIT_CODE_INPUT_FILE_ERROR);
  }
}

/*************************************************/

// Public functions: defined in ModelParams.h

// allocate space for a new ModelParams structure, return a pointer to it
ModelParams *newModelParams(int maxParams) {
  ModelParams *modelParams;

  modelParams = (ModelParams *)malloc(sizeof(ModelParams));
  modelParams->maxParams = maxParams;
  modelParams->numParams = 0;  // for now, anyway
  modelParams->numParamsRead = 0;  // for now, anyway

  // allocate space for vectors within this structure:
  modelParams->params =
      (OneModelParam *)malloc(maxParams * sizeof(OneModelParam));
  // Allocate enough space for reading all params
  modelParams->readIndices = (int *)malloc(maxParams * sizeof(int));

  return modelParams;
}
/*!
 *
 * @param modelParams
 * @param name
 * @param externalLoc
 * @param isRequired
 */
void initializeOneModelParam(ModelParams *modelParams, char *name,
                             double *externalLoc, int isRequired) {
  int paramIndex;  // index of next uninitialized parameter
  OneModelParam *param;  // a pointer to the next uninitialized parameter

  if (allParamsInitialized(modelParams)) {  // all parameters have been
                                            // initialized!
    logError("trying to initialize %s: have already initialized all %d "
             "parameters\n",
             name, modelParams->maxParams);
    logError("Check value of maxParams passed into newModelParams function\n");
    exit(EXIT_CODE_INTERNAL_ERROR);
  }

  // otherwise, get the index of the next uninitialized parameter
  paramIndex = modelParams->numParams;
  // and set param to point to it for easier access
  param = &(modelParams->params[paramIndex]);

  strcpy(param->name, name);
  param->value = externalLoc;
  param->isRequired = isRequired;
  param->isRead = 0;

  modelParams->numParams++;
}

void checkParamFormat(char *line, const char *sep) {
  int numParams = countFields(line, sep);
  if (numParams > 2) {
    logInfo("extra columns in .param file are being ignored (found %d "
            "columns)\n",
            numParams);
  }
}

void readModelParams(ModelParams *modelParams, FILE *paramFile) {
  const char *SEPARATORS = " \t\n\r";  // characters that can separate values
                                       // in parameter files
  const char *COMMENT_CHARS = "!";  // comment characters (ignore everything
                                    // after this on a line)

  char line[256];
  int paramIndex;
  OneModelParam *param;  // a pointer to a single parameter, for easier access
  double value;
  char *errc;
  int isComment;
  char unknownParams[MODEL_PARAM_ERROR_BUFFER_SIZE] = {0};
  char hasUnknownParams = 0;

  // Check for old-style (spatial param) format on first line containing params
  int formatChecked = 0;

  while (fgets(line, sizeof(line), paramFile) != NULL) {  // while not EOF or
                                                          // error
    // If the line exceeded the buffer, discard the remainder of the line so
    // long comments (or trailing columns) are not parsed as new lines.
    if (strchr(line, '\n') == NULL) {
      int ch;
      while ((ch = fgetc(paramFile)) != '\n' && ch != EOF) {
      }
    }

    // remove trailing comments:
    isComment = stripComment(line, COMMENT_CHARS);

    if (!isComment) {  // if this isn't just a comment line or blank line
      // Check for old spatial-param format and warn if appropriate
      if (!formatChecked) {
        checkParamFormat(line, SEPARATORS);
        formatChecked = 1;
      }

      // tokenize line:
      char *pName = strtok(line, SEPARATORS);  // first token = param name
      if (pName == NULL) {
        // stripComment() already skipped blank lines, so this should not
        // happen; guard anyway to avoid passing NULL to string functions.
        continue;
      }

      char *strValue = strtok(NULL, SEPARATORS);  // second token = value
      if (strValue == NULL) {
        logError("Error in parameter file: No value given for parameter %s\n",
                 pName);
        exit(EXIT_CODE_INPUT_FILE_ERROR);
      }

      paramIndex = locateParam(modelParams, pName);

      if (paramIndex == -1) {  // not found
        if (hasUnknownParams) {
          // Check if there's room for ", ", pName, and null terminator
          if (strlen(unknownParams) + strlen(pName) + 3 >
              MODEL_PARAM_ERROR_BUFFER_SIZE) {
            logError(
                "Too many unknown params; please remove some from parameter "
                "file and rerun\n");
            logError("Unknown params include: %s\n", unknownParams);
            exit(EXIT_CODE_INPUT_FILE_ERROR);
          }
          strcat(unknownParams, ", ");
          strcat(unknownParams, pName);
        } else {
          strcat(unknownParams, pName);
          hasUnknownParams = 1;
        }
      } else if (valueSet(modelParams, paramIndex)) {
        logError("reading parameter file: read %s, but this parameter has "
                 "already been set\n",
                 pName);
        exit(EXIT_CODE_INPUT_FILE_ERROR);
      } else {  // otherwise, we're good to go
        if (strcmp(strValue, "*") == 0) {
          // This used to mean "spatially varying" when sipnet supported
          // multiple sites, but now this is an error
          logError("reading parameter %s; '*' is no longer supported\n", pName);
          exit(EXIT_CODE_BAD_PARAMETER_VALUE);
        }
        errno = 0;
        value = strtod(strValue, &errc);
        if (errc == strValue || *errc != '\0' || errno == ERANGE) {
          logError("parameter %s has invalid numeric value: '%s'\n", pName,
                   strValue);
          exit(EXIT_CODE_BAD_PARAMETER_VALUE);
        }
        // set param to point to the appropriate parameter, for easier access
        param = &(modelParams->params[paramIndex]);
        if (!isfinite(value)) {
          logError("parameter %s must be finite; got %.17g\n", param->name,
                   value);
          exit(EXIT_CODE_BAD_PARAMETER_VALUE);
        }
        *(param->value) = value;
        param->isRead = 1;
        // mark this as the next parameter read from file:
        modelParams->readIndices[modelParams->numParamsRead] = paramIndex;
        modelParams->numParamsRead++;
      }  // else (no errors in reading this line from parameter file)
    }  // if !isComment
  }  // while not EOF or error

  // Warn if unknown params were found
  if (hasUnknownParams) {
    logInfo("Unknown param(s) found (and ignored): %s\n", unknownParams);
  }

  // check for error in reading:
  if (ferror(paramFile)) {
    logError("reading file in readModelParams\n");
    logError("ferror = %d\n", ferror(paramFile));
    exit(EXIT_CODE_FILE_OPEN_OR_READ_ERROR);
  }

  checkAllRead(modelParams);  // terminate program if some required parameters
                              // weren't read
}  // readModelParams

// Return numParams, the actual number of parameters that have been
// initialized with initializeOneModelParam
int getnumParams(ModelParams *modelParams) { return modelParams->numParams; }

// Return number of parameters that have been read in from file
int getNumParamsRead(ModelParams *modelParams) {
  return modelParams->numParamsRead;
}

// Find parameter with given name in the parameters vector
// If found, return index in vector, otherwise return -1
int locateParam(ModelParams *modelParams, char *name) {
  int i;
  int found;

  i = 0;
  found = 0;
  while (i < modelParams->numParams && !found) {
    if (strcasecmp(name, modelParams->params[i].name) == 0) {
      found = 1;
    }
    i++;
  }

  if (found) {
    return (i - 1);
  }

  return -1;
}

// Return 1 if parameter i has had its value set, 0 otherwise
int valueSet(ModelParams *modelParams, int i) {
  return modelParams->params[i].isRead;
}

void deleteModelParams(ModelParams *modelParams) {
  // Free space used by ModelParams structure itself:
  free(modelParams->params);
  free(modelParams->readIndices);
  free(modelParams);
}
