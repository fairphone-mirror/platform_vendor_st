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
#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <libgen.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netdb.h>

#include <sys/system_properties.h>

#include <android/log.h>

#include "st_factorytest.h"

#define SYSPROP_OPENING "nfc.fw.is_downloading"

#define PRINTF(...)                                                     \
  __android_log_print(ANDROID_LOG_DEBUG, "stfactorydemo", __VA_ARGS__); \
  printf(__VA_ARGS__);                                                  \
  fflush(stdout)

int compat_mode = 0;

void usage(char *name) {
  if (compat_mode == 0) {
    PRINTF("Usage :  %s [-v] X [Y [Z ...]]\n", name);
    PRINTF(" %s ?? : display this information\n", name);
    PRINTF(" %s [-v] 0 : try open / close NFC only\n", name);
    PRINTF(" %s [-v] 1 : run SWP test for SIM1\n", name);
    PRINTF(" %s [-v] 2 : run SWP test for SIM2\n", name);
    PRINTF(" %s [-v] 3 : run SWP test for SIM1+2\n", name);
    PRINTF(
        " %s [-v] 4 : run antenna self test diagnostic and display the "
        "values\n",
        name);
    PRINTF(" %s [-v] 5 : Card Emulation (eSE) for 2 seconds\n", name);
    PRINTF(" %s [-v] 6 : R/W mode for 2 seconds\n", name);
    PRINTF(" %s [-v] 7 : Get CLF information (FW, HW, Manuf data)\n", name);
    PRINTF(" %s [-v] 8 : Get eSE CPLC information\n", name);
    PRINTF(" %s [-v] 9 : run SWP test for eSE\n", name);
    PRINTF(" %s [-v] 10 : Card Emulation (HCE) for 2 seconds\n", name);
    PRINTF(" %s [-v] 11 : run SWP test for all EEs\n", name);
    PRINTF(
        " %s [-v] 12 : run SPI test (Thales) - needs permissions on st54spi\n",
        name);
    PRINTF(" %s [-v] 13 : eVNA test\n", name);
    PRINTF(" %s =======================\n", name);
    PRINTF(" %s [-v] 90 : force eSE SWP reinit (recreate pipes)\n", name);
#ifdef VENDOR_VERSION
    PRINTF(" %s [-v] 91 : force CLF recovery sequence [only for DEBUG]\n",
           name);
#endif
  } else {
    PRINTF("Usage : %s supports the following options\n", name);
    PRINTF("  -p [item] : test to run, in the following list\n");
    PRINTF("      ese_cplc : read eSE CPLC\n");
    PRINTF("      sst      : test all SWP connections\n");
    PRINTF("      ese_3    : card emulation with eSE\n");
    PRINTF("      chr      : open / close NFC only\n");
    PRINTF("      cui      : card read mode\n");
    PRINTF("      ndi      : read NFC chip ID\n");
    PRINTF("  -s [timeout] : timeout in sec for some tests\n");
    PRINTF("  -v           : enable normal logs from NFC stack for debug\n");
  }
  PRINTF(" %s apdu : special APDU mode for GemShell\n", name);
  PRINTF(" %s vicc : special APDU mode for virtual PC/SC\n", name);
}

int vicc_mode();
int apdu_mode();

#ifdef VENDOR_VERSION
void I2cRecoveryFactory();
#endif

int main(int argc, char *argv[]) {
  NFCSTATUS_t res;
  int ret;
  int argnr = 1;
  int testnr = -1;
  int compat_timeout = 0;
  int isVerbose = 0;

  if ((argc == 2) && (!strcmp(argv[1], "vicc"))) {
    PRINTF("Starting APDU-gate gateway\n");
    PRINTF("  If not already, please run: adb reverse tcp:35963 tcp:35963\n");
    return vicc_mode();
  }

  if ((argc == 2) && (!strcmp(argv[1], "apdu"))) {
    PRINTF("Starting APDU-gate gateway server for GemShell\n");
    PRINTF("  If not already, please run: adb forward tcp:16419 tcp:16419\n");
    return apdu_mode();
  }

  PRINTF("Welcome to ST factorytest library demo\n");
  if (!strcmp(basename(argv[0]), "pnscr")) {
    int c;
    PRINTF("== starting in COMPAT mode\n");
    compat_mode = 1;
    // Parse the command line in compat mode. The supported options are:
    //  pnscr -p ese_cplc  ==> test 8
    //  pnscr -p sst  ==> test 11
    //  pnscr -p ese_3  -s 3  ==> test 5
    //  pnscr -p chr ==> test 0
    //  pnscr -p cui -s 2  ==> test 6
    //  pnscr -p ndi  ==> test 7
    //  pnscr -p hce_3  -s 3  ==> test 10
    while ((c = getopt(argc, argv, "vp:s:")) != -1) {
      switch (c) {
        case 'v':
          isVerbose = 1;
          break;

        case 's':
          compat_timeout = (int)strtol(optarg, NULL, 0);
          break;

        case 'p':
          if (!strcmp(optarg, "ese_cplc")) {
            testnr = 8;
          } else if (!strcmp(optarg, "sst")) {
            testnr = 11;
          } else if (!strcmp(optarg, "ese_3")) {
            testnr = 5;
          } else if (!strcmp(optarg, "chr")) {
            testnr = 0;
          } else if (!strcmp(optarg, "cui")) {
            testnr = 6;
          } else if (!strcmp(optarg, "ndi")) {
            testnr = 7;
          } else if (!strcmp(optarg, "hce_3")) {
            testnr = 10;
          }
          break;

        case '?':
          usage(argv[0]);
          return 0;
      }
    }

    if (testnr == -1) {
      usage(argv[0]);
      return 0;
    }
  } else if ((argc >= 2) && (!strcmp(argv[1], "-v"))) {
    isVerbose = 1;
    argnr++;
  }

  do {
    if (!compat_mode) {
      testnr = 0;
      if ((argnr >= argc) || (argv[argnr][0] == '?')) {
        usage(argv[0]);
        break;
      } else {
        char *endptr = NULL;
        long res = strtol(argv[argnr], &endptr, 0);
        if (endptr != argv[argnr]) {
          testnr = res;
        } else {
          PRINTF("Invalid arg %d: %s\n", argnr, argv[argnr]);
          usage(argv[0]);
          break;
        }
      }
    }

    PRINTF(" === TEST #%d ===\n", testnr);
    PRINTF("Opening NFC...\n");

    ret = __system_property_set(SYSPROP_OPENING, "true");
    if (ret != 0) {
      PRINTF("ERROR: cannot set system property '%s'\n", SYSPROP_OPENING);
    }

    res = ST_TestMode_open(isVerbose);
    PRINTF("... %s\n", res == NFCSTATUS_SUCCESS ? "Success" : "FAILED");

    ret = __system_property_set(SYSPROP_OPENING,
                                res == NFCSTATUS_SUCCESS ? "false" : "FAILED");
    if (ret != 0) {
      PRINTF("ERROR: cannot set system property '%s'\n", SYSPROP_OPENING);
    }

    if (res != NFCSTATUS_SUCCESS) {
      break;
    }

    switch (testnr) {
      case 0:  // do nothing
        PRINTF("chr_succeed !!!\n");
        break;

      case 1:  // SIM1 test
      {
        PRINTF("SIM 1 SWP test...\n");
        res = ST_SwpTest(1);
        PRINTF("... %s\n", res == NFCSTATUS_SUCCESS ? "Success" : "FAILED");
      } break;

      case 2:  // SIM2 test
      {
        PRINTF("SIM 2 SWP test...\n");
        res = ST_SwpTest(2);
        PRINTF("... %s\n", res == NFCSTATUS_SUCCESS ? "Success" : "FAILED");
      } break;

      case 3:  // SIM1 + SIM2 test
      {
        int res1, res2;
        PRINTF("SIM 1 & 2 SWP test...\n");
        res1 = ST_SwpTest(1);
        res2 = ST_SwpTest(2);
        PRINTF("... SIM1: %s  SIM2: %s\n",
               res1 == NFCSTATUS_SUCCESS ? "Success" : "FAILED",
               res2 == NFCSTATUS_SUCCESS ? "Success" : "FAILED");
      } break;

      case 4:  // antenna diagnostic
      {
        phAntenna_St_Resp_t values;
        PRINTF("Antenna Diagnostic...\n");
        res = ST_AntennaSelfTest(&values);
        PRINTF("... %s\n", res == NFCSTATUS_SUCCESS ? "Success" : "FAILED");
        if (res == NFCSTATUS_SUCCESS) {
          if (values.version == 0) {
            if (values.VDDRF != 0) {
              PRINTF("  Diff Amp : %hu\n", values.Diff_Amplitude);
              PRINTF("  Diff Pha : %hu\n", values.Diff_Phase);
              PRINTF("  RFO1 Amp : %hu\n", values.RFO1_Amplitude);
              PRINTF("  RFO1 Pha : %hu\n", values.RFO1_Phase);
              PRINTF("  RFO2 Amp : %hu\n", values.RFO2_Amplitude);
              PRINTF("  RFO2 Pha : %hu\n", values.RFO2_Phase);
              PRINTF("  VDD_RF   : %hhu\n", values.VDDRF);
            } else {
              PRINTF("  Diff Amp : %hu\n", values.Diff_Amplitude);
              PRINTF("  RFO1 Amp : %hu\n", values.RFO1_Amplitude);
              PRINTF("  RFO2 Amp : %hu\n", values.RFO2_Amplitude);
              PRINTF("  I@VDDRF  : %hu\n", values.Diff_Phase);
              PRINTF("  Ampl diff: %hu\n", values.RFO1_Phase);
              PRINTF("  SE1-SE2  : %hu\n", values.RFO2_Phase);
            }
          } else if (values.version == 3) {
            // ST54L
            PRINTF("  Measured RFI value :\n");
            PRINTF("    - I channel (unloaded): %d\n", values.I_raw_unloaded);
            PRINTF("    - Q channel (unloaded): %d\n", values.Q_raw_unloaded);
            PRINTF("    - I channel (SE1) raw : %d\n", values.I_raw_SE1);
            PRINTF("    - Q channel (SE1) raw : %d\n", values.Q_raw_SE1);
            PRINTF("    - I channel (SE2) raw : %d\n", values.I_raw_SE2);
            PRINTF("    - Q channel (SE2) raw : %d\n", values.Q_raw_SE2);

            PRINTF("  Computed RFI values:\n");
            PRINTF("    - AM  : %dmV\n", values.AM_computed);
            PRINTF("    - SE1 : %dmV\n", values.SE1_computed);
            PRINTF("    - SE2 : %dmV\n", values.SE2_computed);
            PRINTF("    - PM  : %.3f°\n", values.PM_computed);

            PRINTF("  Measured Idd_RF      : %dmA\n", values.idd_rf);
            PRINTF("  Measured temperature : %.1f°C\n",
                   (float)values.temp_calib / 10);
            PRINTF("  Measured Vbat        : %dmV\n", values.vbat_calib);
            PRINTF("  Measured Vdd_TX      : %dmV\n", values.vddtx_calib);
            PRINTF("  Measured Vdd_RF      : %dmV\n", values.vddrf_calib);
          }
        }
      } break;

      case 5:  // CE test
      {
        int act = 0;
        if (compat_timeout == 0) compat_timeout = 2;
        PRINTF("Card Emulation test... (%d sec)\n", compat_timeout);
        res = ST_eSE_CE_Test(compat_timeout, &act);
        PRINTF("... %s\n", res == NFCSTATUS_SUCCESS ? "Success" : "FAILED");
        if (res == NFCSTATUS_SUCCESS) PRINTF("ese_3 succeed\n");
        if (act > 0) {
          PRINTF("Card Emulation Activated!\n");
        }
      } break;

      case 6:  // RW test
      {
        if (compat_timeout == 0) compat_timeout = 2;
        PRINTF("Read/Write test... (%d sec)\n", compat_timeout);
        res = ST_RW_Test(compat_timeout);
        PRINTF("... %s\n", res == NFCSTATUS_SUCCESS ? "Success" : "FAILED");
        if (res == NFCSTATUS_SUCCESS) PRINTF("cui succeed\n");
      } break;

      case 7:  // CLF info
      {
        char fw_version[11];  // 11.22.3344
        char hw_version[6];   // 11.22
        char unique_sn[15];   // 11223344556677
        char product_id[5];   // 1122

        PRINTF("CLF information test...\n");
        res = ST_CLF_getInfo(fw_version, hw_version, unique_sn, product_id);
        PRINTF("... %s\n", res == NFCSTATUS_SUCCESS ? "Success" : "FAILED");
        if (res == NFCSTATUS_SUCCESS) {
          PRINTF("CLF FW version: %s\n", fw_version);
          PRINTF("CLF HW version: %s\n", hw_version);
          PRINTF("CLF Unique s/n: %s\n", unique_sn);
          PRINTF("CLF Product Id: %s\n", product_id);

          if (compat_mode) {
            PRINTF("Die ID: %s\n", unique_sn);
          }
        }
      } break;

      case 8:  // CPLC
      {
        char cplc[85];  // 42 bytes CPLC
        PRINTF("eSE CPLC information test...\n");
        res = ST_eSE_getCPLC(cplc);
        PRINTF("... %s\n", res == NFCSTATUS_SUCCESS ? "Success" : "FAILED");
        if (res == NFCSTATUS_SUCCESS) {
          PRINTF("CPLC: %s\n", cplc);
          PRINTF("ESE Response OK !!!\n");
        }
        res = ST_eSE_apdugate_on();
        if (res != NFCSTATUS_SUCCESS) break;

        do {
          uint8_t selectPatchsd[] = {0x00, 0xA4, 0x04, 0x00, 0x09, 0xA0, 0x00,
                                     0x00, 0x00, 0x30, 0xFF, 0x55, 0x50, 0x01};
          uint8_t getTagFC[] = {0x80, 0xCA, 0x00, 0xFC, 0x00};
          uint8_t selectIsd[] = {0x00, 0xA4, 0x04, 0x00, 0x08, 0xA0, 0x00,
                                 0x00, 0x01, 0x51, 0x00, 0x00, 0x00};
          uint8_t getCplc[] = {0x80, 0xCA, 0x9F, 0x7F, 0x00};
          uint8_t getTagFE[] = {0x80, 0xCA, 0x00, 0xFE, 0x00};
          uint8_t getTag45[] = {0x80, 0xCA, 0x00, 0x45, 0x00};
          uint8_t getTag46[] = {0x80, 0xCA, 0x00, 0x46, 0x32};
          uint8_t getTagFD[] = {0x80, 0xCA, 0x00, 0xFD, 0x00};
          uint8_t rapdu[255];
          size_t rapdulen = sizeof(rapdu);

          res = ST_eSE_apdugate_transmit(sizeof(selectPatchsd), selectPatchsd,
                                         &rapdulen, rapdu);
          if ((res != NFCSTATUS_SUCCESS) || (rapdulen < 2) ||
              (rapdu[rapdulen - 2] != 0x90)) {
            PRINTF("Select PatchSD failed, ignore and continue\n");
            // break;
          }

          rapdulen = sizeof(rapdu);
          res = ST_eSE_apdugate_transmit(sizeof(getTagFC), getTagFC, &rapdulen,
                                         rapdu);
          if ((res != NFCSTATUS_SUCCESS) || (rapdu[rapdulen - 2] != 0x90)) {
            PRINTF("get tag FC failed\n");
          } else {
            PRINTF("Tag FC:\n");
            if (rapdulen == 14) {
              PRINTF(
                  " - "
                  "%02hhx%02hhx%02hhx%02hhx%02hhx%02hhx%02hhx%02hhx%02hhx%02hhx"
                  "%02hhx\n",
                  rapdu[1], rapdu[2], rapdu[3], rapdu[4], rapdu[5], rapdu[6],
                  rapdu[7], rapdu[8], rapdu[9], rapdu[10], rapdu[11]);
              if (rapdu[6] == 0x35 && rapdu[7] == 0x36 && rapdu[8] == 0x32 &&
                  rapdu[9] == 0x39) {
                PRINTF(" - Identified configuration: CG8\n");
              } else if (rapdu[6] == 0x34 && rapdu[7] == 0x37 &&
                         rapdu[8] == 0x34 && rapdu[9] == 0x36) {
                PRINTF(" - Identified configuration: CF2\n");
              } else if (rapdu[6] == 0x33 && rapdu[7] == 0x33 &&
                         rapdu[8] == 0x30 && rapdu[9] == 0x31) {
                PRINTF(" - Identified configuration: CC8\n");
              } else if (rapdu[6] == 0x32 && rapdu[7] == 0x35 &&
                         rapdu[8] == 0x30 && rapdu[9] == 0x32) {
                PRINTF(" - Identified configuration: CC1\n");
              } else if (rapdu[6] == 0x30 && rapdu[7] == 0x33 &&
                         rapdu[8] == 0x38 && rapdu[9] == 0x33) {
                PRINTF(" - Identified configuration: CB3\n");
              }
            } else {
              PRINTF(" - (unknown rsp length: %zu != 14)\n", rapdulen);
            }
          }

          rapdulen = sizeof(rapdu);
          res = ST_eSE_apdugate_transmit(sizeof(selectIsd), selectIsd,
                                         &rapdulen, rapdu);
          if ((res != NFCSTATUS_SUCCESS) || (rapdulen < 2) ||
              (rapdu[rapdulen - 2] != 0x90)) {
            PRINTF("Select ISD failed\n");
            break;
          }

          rapdulen = sizeof(rapdu);
          res = ST_eSE_apdugate_transmit(sizeof(getCplc), getCplc, &rapdulen,
                                         rapdu);
          if ((res != NFCSTATUS_SUCCESS) || (rapdu[rapdulen - 2] != 0x90)) {
            PRINTF("get CPLC failed or unknown\n");
          } else if (rapdulen != 47) {
            PRINTF("get CPLC response with unexpected length %zu != 47\n",
                   rapdulen);
          } else {
            PRINTF(
                " Data from CPLC (if ST54L., ref to 'Using Connected eSE 5.3.4 "
                "sample_CB3_CC1_CC8_CF2_CG8_V1.11'):\n");
            PRINTF(" - OS Version bytes: %hhx%hhx%hhx%hhx\n", rapdu[9],
                   rapdu[10], rapdu[11], rapdu[12]);
            PRINTF(" - SEID bytes: %hhx%hhx%hhx%hhx\n", rapdu[15], rapdu[16],
                   rapdu[17], rapdu[18]);
            PRINTF(" - Product Configuration bytes: %hhx%hhx%hhx%hhx\n",
                   rapdu[41], rapdu[42], rapdu[43], rapdu[44]);
          }

          rapdulen = sizeof(rapdu);
          res = ST_eSE_apdugate_transmit(sizeof(getTag46), getTag46, &rapdulen,
                                         rapdu);
          if ((res != NFCSTATUS_SUCCESS) || (rapdu[rapdulen - 2] != 0x90)) {
            PRINTF("get tag 46 failed or unknown\n");
          } else if (rapdulen != 0x34) {
            PRINTF("get tag 46 unexpected response length 0x%zx != 0x34\n",
                   rapdulen);
          } else {
            PRINTF("Tag 46:\n");
            PRINTF(
                " - chip serial number: "
                "%02hhx%02hhx%02hhx%02hhx%02hhx%02hhx%02hhx\n",
                rapdu[11], rapdu[12], rapdu[13], rapdu[14], rapdu[15],
                rapdu[16], rapdu[17]);
            if ((rapdu[21] == 0x43) && (rapdu[22] == 0x4B)) {
              PRINTF(" - configuration: Combo OS for ST54K (434B)\n");
            } else if ((rapdu[21] == 0x43) && (rapdu[22] == 0x4A)) {
              PRINTF(" - configuration: Combo OS for ST54J (434A)\n");
            } else if ((rapdu[21] == 0x45) && (rapdu[22] == 0x58)) {
              PRINTF(" - configuration: eSE-only ST54J/K (4558)\n");
            }
            PRINTF(
                " - OS release date (if ST54J/K): %02hhx%02hhx/%02hhx/%02hhx "
                "(YYYY/MM/DD)\n",
                rapdu[47], rapdu[48], rapdu[45], rapdu[46]);
          }

          rapdulen = sizeof(rapdu);
          res = ST_eSE_apdugate_transmit(sizeof(getTagFE), getTagFE, &rapdulen,
                                         rapdu);
          if ((res != NFCSTATUS_SUCCESS) || (rapdu[rapdulen - 2] != 0x90)) {
            PRINTF("get tag FE failed or unknown\n");
          } else {
            uint8_t offset = 0;

            // ST54J : fe 15 06 0a 2b 06 01 04 01 2a 02 6e 01 03 06 07 d0 02 3f
            // 15 46 01 10 ST54L : fe 17 06 0c 2b 06 01 04 01 2a 02 6e 01 03 01
            // 00 06 07 d0 02 6a 15 9b 01 09
            if (rapdulen == 27) {
              offset = 2;
            }

            if ((rapdulen != 25) && (rapdulen != 27)) {
              PRINTF(
                  "Tag FE (Platform Identification Data): unexpected rsp "
                  "length %zu\n",
                  rapdulen);
            } else {
              PRINTF("Tag FE (Platform Identification Data):\n");
              PRINTF(" - chip identification: %02hhx%02hhx%02hhx\n",
                     rapdu[16 + offset], rapdu[17 + offset],
                     rapdu[18 + offset]);
              PRINTF(" - OS family: %02hhx%02hhx\n", rapdu[19 + offset],
                     rapdu[20 + offset]);
              PRINTF(" - OS release: %02hhx%02hhx\n", rapdu[21 + offset],
                     rapdu[22 + offset]);
            }
          }

          rapdulen = sizeof(rapdu);
          res = ST_eSE_apdugate_transmit(sizeof(getTagFD), getTagFD, &rapdulen,
                                         rapdu);
          if ((res != NFCSTATUS_SUCCESS) || (rapdulen != 8) ||
              (rapdu[rapdulen - 2] != 0x90)) {
            PRINTF("get tag FD failed or unknown\n");
          } else {
            PRINTF("Tag FD (OS update identification):\n");
            PRINTF(" - version: %02hhx%02hhx.%02hhx%02hhx\n", rapdu[2],
                   rapdu[3], rapdu[4], rapdu[5]);
          }

          rapdulen = sizeof(rapdu);
          res = ST_eSE_apdugate_transmit(sizeof(getTag45), getTag45, &rapdulen,
                                         rapdu);
          if ((res != NFCSTATUS_SUCCESS) || (rapdulen != 20) ||
              (rapdu[rapdulen - 2] != 0x90)) {
            PRINTF("get tag 45 failed or unknown\n");
          } else {
            PRINTF("Tag 45:\n");
            PRINTF(
                " - SEID: "
                "%02hhx%02hhx%02hhx%02hhx%02hhx%02hhx%02hhx%02hhx%02hhx%02hhx%"
                "02hhx%02hhx%02hhx%02hhx%02hhx%02hhx\n",
                rapdu[2], rapdu[3], rapdu[4], rapdu[5], rapdu[6], rapdu[7],
                rapdu[8], rapdu[9], rapdu[10], rapdu[11], rapdu[12], rapdu[13],
                rapdu[14], rapdu[15], rapdu[16], rapdu[17]);
          }

        } while (0);

        (void)ST_eSE_apdugate_off();

      } break;

      case 9:  // eSE SWP test
      {
        PRINTF("eSE SWP test...\n");
        res = ST_SwpTest(3);
        PRINTF("... %s\n", res == NFCSTATUS_SUCCESS ? "Success" : "FAILED");
      } break;

      case 10:  // HCE test
      {
        int act = 0;
        PRINTF("Host Card Emulation test... (2 sec)\n");
        res = ST_HCE_CE_Test(2, &act);
        PRINTF("... %s\n", res == NFCSTATUS_SUCCESS ? "Success" : "FAILED");
        if (res == NFCSTATUS_SUCCESS) PRINTF("hce_3 succeed\n");
        if (act > 0) {
          PRINTF("Host Card Emulation Activated!\n");
        }
      } break;

      case 11:  // test each SWP
      {
        int res;
        PRINTF("SWP tests...\n");
        res = ST_SwpTest(1);
        PRINTF(" SWP1_1(UICC1) Link %s\n",
               res == NFCSTATUS_SUCCESS ? "OK" : "Dead");
        res = ST_SwpTest(4);
        PRINTF(" SWP2(ESE) Link %s\n",
               res == NFCSTATUS_SUCCESS ? "OK" : "Dead");
        res = ST_SwpTest(2);
        PRINTF(" SWP1_2(UICC2) Link %s\n",
               res == NFCSTATUS_SUCCESS ? "OK" : "Dead");
      } break;

      case 12:  // test SPI
      {
        char cplc[85];  // 42 bytes CPLC
        int res;
        PRINTF("SPI(Thales) test...\n");
        res = ST_SPI_Thales_test(cplc);
        PRINTF(" SPI Link %s\n", res == NFCSTATUS_SUCCESS ? "OK" : "Dead");
        if (res == NFCSTATUS_SUCCESS) {
          PRINTF("CPLC: %s\n", cplc);
        }
      } break;

      case 13:  // eVNA test
      {
        uint32_t f;
        PRINTF("eVNA test...\n");
        res = ST_AntennaFreqVNA(&f);
        PRINTF("... %s\n", res == NFCSTATUS_SUCCESS ? "Success" : "FAILED");
        if (res == NFCSTATUS_SUCCESS) {
          PRINTF("Frequency: %d kHz\n", f);
        }
      } break;

      case 90:  // eSE reinit
      {
        PRINTF("eSE reinit...\n");
        res = ST_eSE_reinit();
        PRINTF("... %s\n", res == NFCSTATUS_SUCCESS ? "Success" : "FAILED");
      } break;

#ifdef VENDOR_VERSION
      case 91:  // CLF recovery
      {
        PRINTF("CLF recover...\n");
        I2cRecoveryFactory();
        PRINTF("CLF recover done, wait 500ms...\n");
        usleep(500000);
        // Do not try to close in this case.
        return 0;
      } break;
#endif

      default:
        PRINTF("Test item #%d not supported\n", testnr);
        usage(argv[0]);
    }

    PRINTF("Closing NFC...\n");
    res = ST_TestMode_close();
    PRINTF("... %s\n", res == NFCSTATUS_SUCCESS ? "Success" : "FAILED");

    argnr++;
  } while ((argnr < argc) && (!compat_mode));

  PRINTF("Bye\n");
  return 0;
}

#define VPCD_CTRL_LEN 1

#define VPCD_CTRL_OFF 0
#define VPCD_CTRL_ON 1
#define VPCD_CTRL_RESET 2
#define VPCD_CTRL_ATR 4

#define VPCDPORT (uint16_t)35963

static ssize_t sendrapdu(int sock, unsigned char *rapdu, size_t len);
static ssize_t sendall(int sock, const void *buffer, size_t size);
static ssize_t recvall(int sock, void *buffer, size_t size);

int vicc_mode() {
  int sock = -1;
  struct addrinfo hints, *res = NULL, *cur;
  char _port[10];
  unsigned char *capdu = NULL;

  PRINTF("Starting...\n");
redo:
  // Connect to virtual PCSC reader
  // the BixVReaderInstaller.msi has created a device
  // that listens on VPCDPORT
  // once we connect to this, we will receive commands.
  if (snprintf(_port, sizeof _port, "%hu", VPCDPORT) < 0) goto err;
  _port[(sizeof _port) - 1] = '\0';

  memset(&hints, 0, sizeof(hints));
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_flags = AI_NUMERICSERV;
  if (getaddrinfo(NULL, _port, &hints, &res) != 0) goto err;

  for (cur = res; cur; cur = cur->ai_next) {
    sock = socket(cur->ai_family, cur->ai_socktype, cur->ai_protocol);
    if (sock < 0) continue;

    if (connect(sock, cur->ai_addr, cur->ai_addrlen) != -1) break;

    close(sock);
    sock = -1;
  }

  if (sock < 0) {
    PRINTF(
        "Failed to connect to local port %hu, did you install the driver ?\n",
        VPCDPORT);
    goto err;
  }

  /* Now we are connected to the PC/SC virtual driver */
  while (sock >= 0) {
    // Wait for the next message
    uint16_t size;
    ssize_t r;
    unsigned char *p = NULL;
    int ret;

    r = recvall(sock, &size, sizeof size);
    if (r < (ssize_t)(sizeof size)) {
      close(sock);
      sock = -1;
      PRINTF("Failed to read from virtual pcsc driver\n");
      break;
    }

    size = ntohs(size);
    if (size == 0) {
      close(sock);
      sock = -1;
      PRINTF("Read 0-length command from virtual pcsc driver\n");
      break;
    }

    p = realloc(capdu, size);
    if (p == NULL) {
      PRINTF("Out of memory to realloc to %hu\n", size);
      close(sock);
      goto err;
    }
    capdu = p;

    r = recvall(sock, capdu, size);
    if (r < size) {
      close(sock);
      sock = -1;
      PRINTF("Failed to read full msg (%hu) from virtual pcsc driver\n", size);
      break;
    }

    PRINTF("R:%dB\n", size);

    if (size == VPCD_CTRL_LEN) {
      switch (capdu[0]) {
        case VPCD_CTRL_OFF:
          PRINTF("R:VPCD_CTRL_OFF\n");
          ret = ST_eSE_apdugate_off();
          PRINTF(" APDU gate Link Down: %s\n",
                 ret == NFCSTATUS_SUCCESS ? "OK" : "Failed");
          ret = ST_TestMode_close();
          PRINTF(" NFC chip off: %s\n",
                 ret == NFCSTATUS_SUCCESS ? "OK" : "Failed");
          break;
        case VPCD_CTRL_ON:
          PRINTF("R:VPCD_CTRL_ON\n");
          ret = ST_eSE_apdugate_on();
          PRINTF(" APDU gate Link Up: %s\n",
                 ret == NFCSTATUS_SUCCESS ? "OK" : "Failed");
          break;
        case VPCD_CTRL_RESET:
          PRINTF("R:VPCD_CTRL_RESET\n");
          ret = ST_eSE_apdugate_off();
          PRINTF(" APDU gate Link Down: %s\n",
                 ret == NFCSTATUS_SUCCESS ? "OK" : "Failed");
          ret = ST_TestMode_close();
          PRINTF(" NFC chip off: %s\n",
                 ret == NFCSTATUS_SUCCESS ? "OK" : "Failed");
          ret = ST_eSE_apdugate_on();
          PRINTF(" APDU gate Link Up: %s\n",
                 ret == NFCSTATUS_SUCCESS ? "OK" : "Failed");
          break;
        case VPCD_CTRL_ATR:
          PRINTF("R:VPCD_CTRL_ATR\n");
          uint8_t atr[256];
          size_t atrlen = sizeof(atr);

          ret = ST_eSE_apdugate_getATR(&atrlen, atr);
          if (ret != NFCSTATUS_SUCCESS) {
            PRINTF("Failed to read ATR\n");
            close(sock);
            sock = -1;
            break;
          }
          // Send ATR
          if (0 > sendrapdu(sock, atr, atrlen)) {
            PRINTF("Failed to send back dummy ATR\n");
            close(sock);
            sock = -1;
            break;
          } else {
            char b[31];
            for (int i = 0; i < 10 && i < (int)atrlen; i++)
              sprintf(b + (3 * i), "%02hhx ", atr[i]);
            PRINTF("S:ATR:%s...\n", b);
          }
          break;
        default:
          PRINTF("Received unknown command from pcsc reader driver\n");
          close(sock);
          sock = -1;
      }
      if (sock < 0) break;
    } else {
      // We received an APDU
      uint8_t rapdu[32768];
      size_t rapdulen = sizeof(rapdu);
      char b[31];

      for (int i = 0; i < 10 && i < (int)size; i++)
        sprintf(b + (3 * i), "%02hhx ", capdu[i]);
      PRINTF("R:%s...\n", b);

      ret = ST_eSE_apdugate_transmit(size, capdu, &rapdulen, rapdu);
      if (ret != NFCSTATUS_SUCCESS) {
        PRINTF("Failed to exchange APDU\n");
        close(sock);
        sock = -1;
        break;
      }
      // Send R-APDU
      if (0 > sendrapdu(sock, rapdu, rapdulen)) {
        PRINTF("Failed to send back R-APDU\n");
        close(sock);
        sock = -1;
        break;
      } else {
        for (int i = 0; i < 10 && i < (int)rapdulen; i++)
          sprintf(b + (3 * i), "%02hhx ", rapdu[i]);
        PRINTF("S:%s...\n", b);
      }
    }
  }
  PRINTF("Socket disconnected, restart in 100ms...\n");
  usleep(100000);
  goto redo;

  return 0;
err:
  PRINTF("An unrecoverable error occurred\n");
  return -1;
}

static ssize_t sendall(int sock, const void *buffer, size_t size) {
  size_t sent;
  ssize_t r;

  /* FIXME we should actually check the length instead of simply casting from
   * size_t to ssize_t (or int), which have both the same width! */
  for (sent = 0; sent < size; sent += r) {
    r = send(sock, (void *)(((unsigned char *)buffer) + sent), (size - sent),
             MSG_NOSIGNAL);

    if (r < 0) return r;
  }

  return (ssize_t)sent;
}

static ssize_t recvall(int sock, void *buffer, size_t size) {
  return recv(sock, buffer, size, MSG_WAITALL | MSG_NOSIGNAL);
}

static ssize_t sendrapdu(int sock, unsigned char *rapdu, size_t len) {
  ssize_t r;
  uint16_t size;

  if (len > 0xFFFF) {
    PRINTF("Trying to send too long message\n");
    return -1;
  }
  PRINTF("S:%zdB\n", len);

  size = htons((unsigned short)len);
  r = sendall(sock, (void *)&size, sizeof size);
  if (r == sizeof size) /* send message */
    r = sendall(sock, rapdu, len);

  return r;
}

#define GS_MTY_ATR_REQUEST 0x00
#define GS_MTY_APDU_REQUEST 0x01
#define GS_MTY_STATUS_REQUEST 0x02

#define GS_NAD_CLIENT 0x21
#define GS_NAD_SERVER 0x12

#define GSPORT (uint16_t)16419

int apdu_send(int sock, uint8_t mty, size_t len, uint8_t *data) {
  uint8_t hdr[4];
  ssize_t r;

  hdr[0] = mty;
  hdr[1] = GS_NAD_SERVER;
  hdr[2] = (len >> 8) & 0xFF;
  hdr[3] = len & 0xFF;

  if (len > 0xFFFF) {
    PRINTF("Trying to send too long message\n");
    return -1;
  }
  PRINTF("S: MTY:%02hhx LEN:%zdB\n", mty, len);

  r = sendall(sock, hdr, sizeof hdr);
  if (r == sizeof hdr) /* send message */
    r = sendall(sock, data, len);

  if (r < 0) {
    PRINTF("apdu_send failed: %s\n", strerror(errno));
  }
  return r;
}

int apdu_mode() {
  int srvsock = -1;
  socklen_t yes = 1;
  struct sockaddr_in server_sockaddr;

  unsigned char *capdu = NULL;

  PRINTF("Starting server...\n");

  srvsock = socket(AF_INET, SOCK_STREAM, 0);
  if (srvsock < 0) {
    PRINTF("Failed to create a socket\n");
    goto err;
  }

  if (setsockopt(srvsock, SOL_SOCKET, SO_REUSEADDR, (void *)&yes, sizeof yes) !=
      0)
    goto err;

  memset(&server_sockaddr, 0, sizeof server_sockaddr);
  server_sockaddr.sin_family = PF_INET;
  server_sockaddr.sin_port = htons(GSPORT);
  server_sockaddr.sin_addr.s_addr = htonl(INADDR_ANY);

  if (bind(srvsock, (struct sockaddr *)&server_sockaddr,
           sizeof server_sockaddr) != 0) {
    perror(NULL);
    goto err;
  }

  if (listen(srvsock, 1) != 0) {
    perror(NULL);
    goto err;
  }

  PRINTF(
      "Server ready, you can start GemShell (don t forget adb forward)...\n");

  do {
    // Accept next client
    int clisock = -1;
    struct sockaddr_in client_sockaddr;
    socklen_t client_socklen = sizeof client_sockaddr;
    int ret;

    PRINTF("Waiting incoming connection\n");
    clisock =
        accept(srvsock, (struct sockaddr *)&client_sockaddr, &client_socklen);
    if (clisock == -1) {
      PRINTF("Failed to accept client...\n");
      continue;
    }

    PRINTF("Client connected!\n");

    ret = ST_eSE_apdugate_on();
    PRINTF(" APDU gate Link Up: %s\n",
           ret == NFCSTATUS_SUCCESS ? "OK" : "Failed");

    while (clisock >= 0) {
      // Wait for the next message
      uint8_t hdr[4];
      uint16_t size;
      ssize_t r;
      unsigned char *p = NULL;

      r = recvall(clisock, hdr, sizeof hdr);
      if (r < (ssize_t)(sizeof hdr)) {
        close(clisock);
        clisock = -1;
        PRINTF("Failed to read from client, connection closed\n");
        break;
      }

      if (hdr[1] != GS_NAD_CLIENT) {
        close(clisock);
        clisock = -1;
        PRINTF("Received invalid NAD, connection closed\n");
        break;
      }

      size = ((uint16_t)hdr[2] << 8) | (uint16_t)hdr[3];
      if (size > 0) {
        p = realloc(capdu, size);
        if (p == NULL) {
          PRINTF("Out of memory to realloc to %hu\n", size);
          close(clisock);
          goto err;
        }
        capdu = p;

        r = recvall(clisock, capdu, size);
        if (r < size) {
          close(clisock);
          clisock = -1;
          PRINTF("Failed to read full msg (%hu) from client\n", size);
          break;
        }
      }
      PRINTF("R: MTY:%02hhx LEN:%dB\n", hdr[0], size);

      switch (hdr[0]) {
        case GS_MTY_STATUS_REQUEST: {
          uint8_t card_present = 0x04;
          if (apdu_send(clisock, GS_MTY_STATUS_REQUEST, sizeof card_present,
                        &card_present) < (int)sizeof card_present) {
            PRINTF("Failed to send CARD_PRESENT\n");
            close(clisock);
            clisock = -1;
            break;
          }
        } break;

        case GS_MTY_ATR_REQUEST: {
          uint8_t atr[256];
          size_t atrlen = sizeof(atr);

          ret = ST_eSE_apdugate_off();
          PRINTF(" APDU gate Link Down: %s\n",
                 ret == NFCSTATUS_SUCCESS ? "OK" : "Failed");
          ret = ST_TestMode_close();
          PRINTF(" NFC chip off: %s\n",
                 ret == NFCSTATUS_SUCCESS ? "OK" : "Failed");
          ret = ST_eSE_apdugate_on();
          PRINTF(" APDU gate Link Up: %s\n",
                 ret == NFCSTATUS_SUCCESS ? "OK" : "Failed");

          ret = ST_eSE_apdugate_getATR(&atrlen, atr);
          if (ret != NFCSTATUS_SUCCESS) {
            PRINTF("Failed to read ATR\n");
            close(clisock);
            clisock = -1;
            break;
          }
          // Send ATR
          if (apdu_send(clisock, GS_MTY_ATR_REQUEST, atrlen, atr) <
              (int)atrlen) {
            PRINTF("Failed to send back ATR\n");
            close(clisock);
            clisock = -1;
            break;
          } else {
            char b[31];
            for (int i = 0; i < 10 && i < (int)atrlen; i++)
              sprintf(b + (3 * i), "%02hhx ", atr[i]);
            PRINTF("S:ATR:%s...\n", b);
          }
        } break;

        case GS_MTY_APDU_REQUEST: {
          // We received an APDU
          uint8_t rapdu[32768];
          size_t rapdulen = sizeof(rapdu);
          char b[31];

          for (int i = 0; i < 10 && i < (int)size; i++)
            sprintf(b + (3 * i), "%02hhx ", capdu[i]);
          PRINTF("R:%s...\n", b);

          ret = ST_eSE_apdugate_transmit(size, capdu, &rapdulen, rapdu);
          if (ret != NFCSTATUS_SUCCESS) {
            PRINTF("Failed to exchange APDU\n");
            close(clisock);
            clisock = -1;
            break;
          }
          // Send R-APDU
          if (apdu_send(clisock, GS_MTY_APDU_REQUEST, rapdulen, rapdu) <
              (int)rapdulen) {
            PRINTF("Failed to send back R-APDU\n");
            close(clisock);
            clisock = -1;
            break;
          } else {
            for (int i = 0; i < 10 && i < (int)rapdulen; i++)
              sprintf(b + (3 * i), "%02hhx ", rapdu[i]);
            PRINTF("S:%s...\n", b);
          }
        } break;

        default:
          PRINTF("Received unknown MTY from client, connection closed\n");
          close(clisock);
          clisock = -1;
      }
    }
    ret = ST_eSE_apdugate_off();
    PRINTF(" APDU gate Link Down: %s\n",
           ret == NFCSTATUS_SUCCESS ? "OK" : "Failed");
    ret = ST_TestMode_close();
    PRINTF(" NFC chip off: %s\n", ret == NFCSTATUS_SUCCESS ? "OK" : "Failed");

    usleep(100000);

  } while (1);

err:
  PRINTF("An unrecoverable error occurred\n");
  return -1;
}
