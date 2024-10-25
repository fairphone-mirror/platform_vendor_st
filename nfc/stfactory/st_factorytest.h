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

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Status of the commands execution */
#define NFCSTATUS_SUCCESS 0
#define NFCSTATUS_FAILED 1
typedef int NFCSTATUS_t;

/*
 * Sequence of calls for caller:
 *  ST_TestMode_open -> ST_SwpTest -> ST_TestMode_close
 *  ST_TestMode_open -> ST_AntennaSelfTest -> ST_TestMode_close
 *
 * Preconditions:
 *  - NFC is OFF in the device (no other process is accessing the HAL)
 *  - For Antenna test data to be meaningful:
 *    - VDDREF (i.e. VBAT) at known level.
 *    - environment of the device (metal) same as reference data (golden data).
 */

/**
 * Open and initialize the NFC chip for a test.
 * @return NFCSTATUS_t, if NFCSTATUS_FAILED the session is not opened
 *    cause: i2c/irq/nRESET/vcc issue or no FW loaded.
 */
NFCSTATUS_t ST_TestMode_open(int verbose);

/**
 * Close the session with NFC chip so other apps can use.
 * @return NFCSTATUS_t, if NFCSTATUS_FAILED the session is not closed
 *    cause: no cause of failure defined at the moment.
 */
NFCSTATUS_t ST_TestMode_close();

/**
 * Test one SWP line
 * @param swp_line (uint8_t)  1: test SIM1. 2: test SIM2.
 * @return NFCSTATUS_t
 *    NFCSTATUS_SUCCESS : SWP initialization has been completed successfully.
 *    NFCSTATUS_FAILED  : not successful. VCC or SWP line nok with the SIM card
 * (or no SIM card)
 */
NFCSTATUS_t ST_SwpTest(uint8_t swp_line);

#pragma pack(push, 1)
typedef struct phAntenna_St_Resp {
  // Payload of the PROP_TEST_RFI_DIAG_MEAS_GET_RSP data collected (13 bytes).

  // B0:B3 are referred to Diff configuration:
  // Amplitude (2 bytes) and phase (2 bytes) values for a
  // differential driving of antenna
  uint16_t Diff_Amplitude;  // B0:B1
  uint16_t Diff_Phase;      // B2:B3

  // B4:B7 are referred to RFO1,RFI1 configuration
  // Amplitude (2 bytes) and phase (2 bytes) values for a
  // single driving of antenna
  uint16_t RFO1_Amplitude;  // B4:B5
  uint16_t RFO1_Phase;      // B6:B7

  // B8:B11 are referred to RFO2,RFI2 configuration
  // Amplitude (2 bytes) and phase (2 bytes) values for a
  // single driving of antenna
  uint16_t RFO2_Amplitude;  // B8:B9
  uint16_t RFO2_Phase;      // B10:B11

  // B12 is the VDD_RF used for measurements
  uint8_t VDDRF;

  // EXTENSION FOR ST54L+
  uint8_t version;  // 0 for legacy (ST21NFCD/ST54J/K support), 3 for ST54L

  // V3 information
  int16_t I_raw_unloaded;
  int16_t Q_raw_unloaded;
  int16_t I_raw_SE1;
  int16_t Q_raw_SE1;
  int16_t I_raw_SE2;
  int16_t Q_raw_SE2;

  int16_t idd_rf;       // mA
  int16_t temp_calib;   // 1/10 degrees C
  int16_t vbat_calib;   // mV
  int16_t vddtx_calib;  // mV
  int16_t vddrf_calib;  // mV

  int AM_computed;    // mV
  int SE1_computed;   // mV
  int SE2_computed;   // mV
  float PM_computed;  // degrees

} phAntenna_St_Resp_t;
#pragma pack(pop)

/**
 * Antenna self test measures
 * @param phAntenna_St_Resp (phAntenna_St_Resp_t *)  Structure where the
 * collected data is written
 * @return NFCSTATUS_t
 *    NFCSTATUS_SUCCESS : command executed and data written in phAntenna_St_Resp
 *    NFCSTATUS_FAILED  : command failed, phAntenna_St_Resp not updated.
 */
NFCSTATUS_t ST_AntennaSelfTest(
    phAntenna_St_Resp_t* phAntenna_St_Resp /* out */);

// Emulate CE on eSE during X seconds
NFCSTATUS_t ST_eSE_CE_Test(int duration, int* wasactivated);

// Emulate CE on HCE during X seconds
NFCSTATUS_t ST_HCE_CE_Test(int duration, int* wasactivated);

// Detect and read tags during X seconds. Display a message if success
NFCSTATUS_t ST_RW_Test(int duration);

// Retrieve information on the CLF
//  fw: NFC firmware version, 11 char string.
//  hw: NFC hardware version, 6 char string.
//  usn: NFC unique serial number, 15 char string.
//  fw: NFC product identification number, 5 char string.
NFCSTATUS_t ST_CLF_getInfo(char* fw, char* hw, char* usn, char* pid);

// Retrieve CPLC of the eSE  (85 char string)
NFCSTATUS_t ST_eSE_getCPLC(char* cplc);

// Test SPI with Thales T=1 protocol
NFCSTATUS_t ST_SPI_Thales_test(char* cplc);

// APDU gate management
NFCSTATUS_t ST_eSE_apdugate_on();
NFCSTATUS_t ST_eSE_apdugate_off();
NFCSTATUS_t ST_eSE_apdugate_getATR(size_t* atrlen, uint8_t* atr);
NFCSTATUS_t ST_eSE_apdugate_transmit(size_t capdulen, uint8_t* capdu,
                                     size_t* rapdulen, uint8_t* rapdu);

// Search resonance frequency of the circuit. No metal around antenna when
// executed!
NFCSTATUS_t ST_AntennaFreqVNA(uint32_t* freq);

// Force a new initial activation of the eSE on SWP.
NFCSTATUS_t ST_eSE_reinit();

#ifdef __cplusplus
}
#endif