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
 *
 ******************************************************************************/
#include "SpiLayerInterface.h"
#include <sys/time.h>
#include "SpiLayerComm.h"
#include "SpiLayerDriver.h"
#include "Utils.h"
#include "Atp.h"

#define SPI_BITS_PER_WORD 8
#define SPI_MODE SPI_MODE_0

#define KHZ_TO_HZ 1000

/*******************************************************************************
**
** Function         SpiLayerInterface_init
**
** Description      Initialize the SPI link access
**
** Parameters       tSpiDriver     - hardware information
**
** Returns          0 if connection could be initialized, -1 otherwise.
**
*******************************************************************************/
int SpiLayerInterface_init(SpiDriver_config_t *tSpiDriver) {
  FTLOGD("Initializing SPI Driver interface...");

  // Configure the SPI before start the data exchange with the eSE
  const char *spiDevPath = tSpiDriver->pDevName;
  if (SpiLayerDriver_open(spiDevPath) != 0) {
    // Error configuring the SPI bus
    FTLOGE("Error configuring the SPI bus.");
    return -1;
  }
  // Check if ATP file exists
  // If it exists, it means that ATP was previously read and hence we do not
  // need to read it again
  // if (fopen(ATP_FILE_PATH, "rb")) {
  //   FTLOGI("ATP file exists.");
  //   // ATP is stored in the file: load the config from the file and return.
  //   SpiLayerComm_readAtpFromFile(ATP_FILE_PATH);
  //   return 0;
  // }
  //
  // if (fopen(ATP_FILE_PATH_BIS, "rb")) {
  //   FTLOGI("ATP file exists.");
  //   // ATP is stored in the file: load the config from the file and return.
  //   SpiLayerComm_readAtpFromFile(ATP_FILE_PATH_BIS);
  //   return 0;
  // }

  // First of all, read the ATP from the slave
  if (SpiLayerComm_readAtp() != 0) {
    // Error reading the ATP
    FTLOGE("Error reading the ATP.");
    return -1;
  }

  //  FTLOGD("SPI bus working at ATP.msf =  %i KHz", ATP.msf);
  /*  if(ATP.msf < actualFreq) {
        actualFreq = ATP.msf;
        if(SpiLayerDriver_setMaxFreqSpeed(actualFreq * KHZ_TO_HZ) != 0) {
            ALOGE("Error setting frequency.");
            return -1;
        }
    }*/

  // pollInterval = PreferenceHelper_getPollInterval();
  // ALOGD(TAG, "Poll interval read from preferences: %d nanoseconds",
  // pollInterval);

  FTLOGD("SPI Driver interface initialized.");
  return 0;
}

/*******************************************************************************
**
** Function         SpiLayerInterface_transcieveTpdu
**
** Description       Sends a TPDU to the SE, waits for the response
**                   and returns it.
**
** Parameters       cmdTpdu    -The TPDU to be sent.
**                  respTpdu   -The memory position where to store the response.
**                  numberOfBwt-The maximum number of BWT to wait.
**
** Returns          bytesRead if data was read, 0 if timeout expired with
**                  no response, -1 otherwise
**
*******************************************************************************/
int SpiLayerInterface_transcieveTpdu(Tpdu *cmdTpdu, Tpdu *respTpdu,
                                     int numberOfBwt) {
  // Send the incoming Tpdu to the slave
  if (SpiLayerComm_writeTpdu(cmdTpdu) < 0) {
    return -1;
  }

#define DEFAULT_NBWT 1

  if (numberOfBwt <= 0) {
    FTLOGI("Buffer overflow happened, restoring numberOfBwt");
    numberOfBwt = DEFAULT_NBWT;
  }
  // Wait for response
  int result = SpiLayerComm_waitForResponse(respTpdu, numberOfBwt);

  // Unable to receive the response from slave
  if (result == -1) {
    return -1;
  } else if (result == -2) {
    // 0 bytes read
    return 0;
  }

  // Read the response
  int bytesRead = SpiLayerComm_readTpdu(respTpdu);
  if (bytesRead < 0) {
    FTLOGE("Error when reading from SPI interface (%d).", bytesRead);
    return -1;
  }
  FTLOGD("%d bytes read from SPI interface", bytesRead);

  char respTpduHexString[(5 + respTpdu->len) * 3];
  Tpdu_toHexString(respTpdu, respTpduHexString);
  FTLOGD("spiRx < %s", respTpduHexString);
  return bytesRead;
}

/*******************************************************************************
**
** Function         SpiLayerInterface_close
**
** Description      Close the device
**
** Parameters       pDevHandle - device handle
**
** Returns          None
**
*******************************************************************************/
void SpiLayerInterface_close(void *pDevHandle) {
  if (NULL != pDevHandle) {
    FTLOGD("SpiLayerInterface_close");
    SpiLayerDriver_close();
  }
}
