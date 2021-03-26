/******************************************************************************
 *
 *  Copyright (C) 2018 ST Microelectronics S.A.
 *
 *  Licensed under the Apache License, Version 2.0 (the "License");
 *  you may not use this file except in compliance with the License.
 *  You may obtain a copy of the License at:
 *
 *  http://www.apache.org/licenses/LICENSE-2.0
 *
 *  Unless required by applicable law or agreed to in writing, software
 *  distributed under the License is distributed on an "AS IS" BASIS,
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *  See the License for the specific language governing permissions and
 *  limitations under the License.
 *
 ******************************************************************************/
#include <stdio.h>

#include "st_factorytest.h"

void usage(char* name) {
  printf("Usage :  %s X [Y [Z ...]]\n", name);
  printf(" %s ? : display this information\n", name);
  printf(" %s 0 : try open / close NFC only\n", name);
  printf(" %s 1 : run SWP test for SIM1\n", name);
  printf(" %s 2 : run SWP test for SIM2\n", name);
  printf(" %s 3 : run SWP test for SIM1+2\n", name);
  printf(" %s 4 : run antenna self test diagnostic and display the values\n",
         name);
  printf(" %s 5 : Card Emulation for 2 seconds\n", name);
  printf(" %s 6 : R/W mode for 2 seconds\n", name);
}

int main(int argc, char* argv[]) {
  NFCSTATUS_t res;
  int argnr = 1;
  int testnr = 0;
  printf("Welcome to ST factorytest library demo\n");
  if (argc <= 1) {
    usage(argv[0]);
    return 0;
  }
  do {
    testnr = 0;
    if (argv[argnr][0] == '?') {
      usage(argv[0]);
      continue;
    } else {
      int res = argv[argnr][0] - '0';
      if (res >= 0 && res <= 9) {
        testnr = res;
      } else {
        printf("Invalid arg: %s\n", argv[argnr]);
        usage(argv[0]);
        break;
      }
    }

    printf(" === TEST #%d ===\n", testnr);
    printf("Opening NFC...\n");
    res = ST_TestMode_open();
    printf("... %s\n", res == NFCSTATUS_SUCCESS ? "Success" : "FAILED");
    if (res != NFCSTATUS_SUCCESS) {
      break;
    }

    switch (testnr) {
      case 0:  // do nothing
        printf("chr_succeed !!!\n");
        break;

      case 1:  // SIM1 test
      {
        printf("SIM 1 SWP test...\n");
        res = ST_SwpTest(1);
        printf("... %s\n", res == NFCSTATUS_SUCCESS ? "Success" : "FAILED");
      } break;

      case 2:  // SIM2 test
      {
        printf("SIM 2 SWP test...\n");
        res = ST_SwpTest(2);
        printf("... %s\n", res == NFCSTATUS_SUCCESS ? "Success" : "FAILED");
      } break;

      case 3:  // SIM1 + SIM2 test
      {
        int res1, res2;
        printf("SIM 1 & 2 SWP test...\n");
        res1 = ST_SwpTest(1);
        res2 = ST_SwpTest(2);
        printf("... SIM1: %s  SIM2: %s\n",
               res1 == NFCSTATUS_SUCCESS ? "Success" : "FAILED",
               res2 == NFCSTATUS_SUCCESS ? "Success" : "FAILED");
      } break;

      case 4:  // antenna diagnostic
      {
        phAntenna_St_Resp_t values;
        printf("Antenna Diagnostic...\n");
        res = ST_AntennaSelfTest(&values);
        printf("... %s\n", res == NFCSTATUS_SUCCESS ? "Success" : "FAILED");
        if (res == NFCSTATUS_SUCCESS) {
          if (values.VDDRF != 0) {
            printf("  Diff Amp : %hu\n", values.Diff_Amplitude);
            printf("  Diff Pha : %hu\n", values.Diff_Phase);
            printf("  RFO1 Amp : %hu\n", values.RFO1_Amplitude);
            printf("  RFO1 Pha : %hu\n", values.RFO1_Phase);
            printf("  RFO2 Amp : %hu\n", values.RFO2_Amplitude);
            printf("  RFO2 Pha : %hu\n", values.RFO2_Phase);
            printf("  VDD_RF   : %hhu\n", values.VDDRF);
          } else {
            printf("  Diff Amp : %hu\n", values.Diff_Amplitude);
            printf("  RFO1 Amp : %hu\n", values.RFO1_Amplitude);
            printf("  RFO2 Amp : %hu\n", values.RFO2_Amplitude);
            printf("  I@VDDRF  : %hu\n", values.Diff_Phase);
            printf("  Ampl diff: %hu\n", values.RFO1_Phase);
            printf("  SE1-SE2  : %hu\n", values.RFO2_Phase);
          }
        }
      } break;

      case 5:  // CE test
      {
        printf("Card Emulation test...\n");
        res = ST_eSE_CE_Test(2);
        printf("... %s\n", res == NFCSTATUS_SUCCESS ? "Success" : "FAILED");
        if (res == NFCSTATUS_SUCCESS) printf("ese_3 succeed\n");
      } break;

      case 6:  // RW test
      {
        printf("Read/Write test...\n");
        res = ST_RW_Test(2);
        printf("... %s\n", res == NFCSTATUS_SUCCESS ? "Success" : "FAILED");
        if (res == NFCSTATUS_SUCCESS) printf("cui succeed\n");
      } break;

      default:
        printf("Test item #%d not supported\n", testnr);
        usage(argv[0]);
    }

    printf("Closing NFC...\n");
    res = ST_TestMode_close();
    printf("... %s\n", res == NFCSTATUS_SUCCESS ? "Success" : "FAILED");

    argnr++;
  } while (argnr < argc);

  printf("Bye\n");
  return 0;
}
