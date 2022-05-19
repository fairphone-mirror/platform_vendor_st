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

#include "SpiLayerComm.h"
#include <errno.h>
#include <stdbool.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include "SpiLayerDriver.h"
#include "Atp.h"
#include "Tpdu.h"
#include "Utils.h"

int pollInterval;
int ApduRespLen = 0;
char ApduTestArray[256];

/*******************************************************************************
**
** Function         SpiLayerComm_waitForAtpLength
**
** Description      Starts the polling mechanism to read the length of the ATP.
**
** Parameters       none.
**
** Returns          0 if everything is ok, -1 otherwise.
**
*******************************************************************************/

int SpiLayerComm_waitForAtpLength() {
  FTLOGD("%s : Enter ", __func__);
  char spiLecture[256];
  struct timeval startTime;
  struct timeval startTime2;
  struct timeval currentTime;
  unsigned int elapsedTimeInMs = 0;
  unsigned int elapsedTimeInMs2 = 0;
  char spiATPCmd[4] = {0x12, 0xC5, 0x00, 0xD7};

  // Wait PWT before to try to write the ATP Cmd
  gettimeofday(&startTime, 0);

  while (elapsedTimeInMs < DEFAULT_PWT) {
    gettimeofday(&currentTime, 0);
    elapsedTimeInMs = Utils_getElapsedTimeInMs(startTime, currentTime);
  }

  // Try to write the ATP command
  if (SpiLayerDriver_write(spiATPCmd, 4) != 4) {
    FTLOGE("Error writing ATP Cmd");
    return -1;
  }

  // Add a timeout of 300ms to read the ATP answer
  gettimeofday(&startTime, 0);

  // Pull every 2ms
  do {
    // Wait for 2ms
    elapsedTimeInMs2 = 0;
    gettimeofday(&startTime2, 0);
    while (elapsedTimeInMs2 < 2) {
      gettimeofday(&currentTime, 0);
      elapsedTimeInMs2 = Utils_getElapsedTimeInMs(startTime2, currentTime);
    }

    // Try to read the SPI
    if (SpiLayerDriver_read(spiLecture, 1) < 0) {
      FTLOGE("Error reading the ATP NAD");
      return -1;
    }

    gettimeofday(&currentTime, 0);
    elapsedTimeInMs = Utils_getElapsedTimeInMs(startTime, currentTime);
    if (elapsedTimeInMs > 300) {
      FTLOGE("Timeout 300ms to get ATP");
      return -1;
    }
  } while (spiLecture[0] != (char)0x21);

  // Try to read the ATP length
  if (SpiLayerDriver_read(spiLecture, 2) != 2) {
    FTLOGE("Error reading the ATP Length");
    return -1;
  }

  // Check if ATP length read is OK
  if ((spiLecture[1] == (char)0x00) || (spiLecture[1] == (char)0xFF)) {
    FTLOGE("Invalid ATP length read");
    return -2;
  }

  ATP.len = spiLecture[1] + 1;

  return 0;
}

/*******************************************************************************
**
** Function         SpiLayerComm_readAtp
**
** Description      Reads the ATP and stores it in the ATP parameter.
**
** Parameters       none.
**
** Returns          0 if everything is ok, -1 otherwise.
**
*******************************************************************************/

int SpiLayerComm_readAtp() {
  FTLOGD("%s : Enter ", __func__);
  // Read the ATP length
  if (SpiLayerComm_waitForAtpLength() != 0) {
    // Error reading the ATP length
    return -1;
  }

  // Read the rest of the ATP (ATP.len is already set).
  int atpArrayLength = ATP.len + LEN_LENGTH_IN_ATP;
  char atpArray[atpArrayLength];

  if (SpiLayerDriver_read(atpArray, ATP.len) != ATP.len) {
    FTLOGE("Error reading the rest of the ATP");
    return -1;
  }

  char hexString[(ATP.len + 3) * 3];
  Utils_charArrayToHexString(atpArray, ATP.len, hexString);
  FTPRINT("SpiLayerComm_readAtp: spiRx (payload) < %s \n", hexString);
  FTLOGI("ATP read correctly");

  // Put the ATP length at the beginning of the atpArray
  //  for (i = ATP.len; i > 0; i--) {
  //    atpArray[i] = atpArray[i - 1];
  //  }
  //  atpArray[LEN_OFFSET_IN_ATP] = ATP.len;
  //  char atpHex[atpArrayLength * 3];
  //  Utils_charArrayToHexString(atpArray, atpArrayLength, atpHex);
  //  FTLOGD("ATP: %s", atpHex);

  //  return 0;

  // Set-up the ATP into the corresponding struct
  //  if (Atp_setAtp(atpArray) != 0) {
  //    FTLOGE("Error setting ATP");
  //    return -1;
  //  }

  //  FTLOGD("Creating ATP file path = %s", ATP_FILE_PATH);
  //  FILE *atp_file = fopen(ATP_FILE_PATH, "wb+");
  //  if (!atp_file) {
  //    FTLOGE("Error creating ATP file: %d, %s", errno, strerror(errno));
  // return -1;
  // Todo should output an error -1
  //    return 0;
  //  }
  // Save the ATP array to ATP file
  //  fwrite(atpArray, sizeof(atpArray), 1, atp_file);
  //  FTLOGD("ATP file created.");
  //  fclose(atp_file);

  return 0;
}

/*******************************************************************************
**
** Function         SpiLayerComm_SendApdu
**
** Description      Send a given APDU command to the eSE and wait for the
*response.
**
** Parameters       ApduTestCmd The buffer where the APDU command is stored.
**                  len the APDU command length
**
** Returns          0 if everything is ok, -1 otherwise.
**
*******************************************************************************/

int SpiLayerComm_SendApdu(char *ApduTestCmd, int len, char **respBuf,
                          int *respLen) {
  FTLOGD("%s : Enter ", __func__);
  // Read the  length
  if (SpiLayerComm_waitForApduRspHeader(ApduTestCmd, len) != 0) {
    // Error reading the ATP length
    return -1;
  }
  if ((ApduRespLen == 0) && ((ApduTestArray[1] & 0x80) == 0x80)) {
    FTLOGE("S-Block read");
  } else if (SpiLayerDriver_read(ApduTestArray + 3, ApduRespLen) !=
             ApduRespLen) {
    FTLOGE("Error reading the rest of the APDU answer");
    return -1;
  }
  char hexString[(ApduRespLen + 3) * 3];
  Utils_charArrayToHexString(ApduTestArray, ApduRespLen + 3, hexString);
  FTPRINT("SpiLayerComm_SendApdu: spiRx < %s \n", hexString);

  if (respBuf) *respBuf = ApduTestArray + 3;
  if (respLen) *respLen = ApduRespLen - 1;

  return 0;
}

/*******************************************************************************
 **
 ** Function         SpiLayerComm_waitForApduRspHeader
 **
 ** Description      send the APDU and wait for the header of the response.
 **
 ** Parameters       ApduTest The buffer where the APDU command is stored.
 **                  ApduTestLength the APDU command length
 **
 ** Returns          0 if everything is ok, -1 otherwise.
 **
 *******************************************************************************/

int SpiLayerComm_waitForApduRspHeader(char *ApduTest, int ApduTestLength) {
  FTLOGD("%s : Enter ", __func__);
  char spiLecture[256];
  struct timeval startTime;
  struct timeval startTime2;
  struct timeval currentTime;
  unsigned int elapsedTimeInMs = 0;
  unsigned int elapsedTimeInMs2 = 0;

  // Wait PWT before to try to write the ATP Cmd
  gettimeofday(&startTime, 0);

  while (elapsedTimeInMs < DEFAULT_PWT) {
    gettimeofday(&currentTime, 0);
    elapsedTimeInMs = Utils_getElapsedTimeInMs(startTime, currentTime);
  }

  // Try to write the APDU command
  if (SpiLayerDriver_write(ApduTest, ApduTestLength) != ApduTestLength) {
    FTLOGE("Error writing APDU test Cmd");
    return -1;
  }

  // Add a timeout of 300ms to read the ATP answer
  gettimeofday(&startTime, 0);

  // Pull every 2ms
  do {
    // Wait for 2ms
    elapsedTimeInMs2 = 0;
    gettimeofday(&startTime2, 0);
    while (elapsedTimeInMs2 < 2) {
      gettimeofday(&currentTime, 0);
      elapsedTimeInMs2 = Utils_getElapsedTimeInMs(startTime2, currentTime);
    }

    // Try to read the SPI
    if (SpiLayerDriver_read(spiLecture, 1) < 0) {
      FTLOGE("Error reading the ATP NAD");
      return -1;
    }

    gettimeofday(&currentTime, 0);
    elapsedTimeInMs = Utils_getElapsedTimeInMs(startTime, currentTime);
    if (elapsedTimeInMs > 300) {
      FTLOGE("Timeout 300ms to get APDU test command");
      return -1;
    }
  } while (spiLecture[0] != (char)0x21);

  // Try to read the APDU rsp length
  if (SpiLayerDriver_read(spiLecture + 1, 2) != 2) {
    FTLOGE("Error reading the APDU resp payload length");
    return -1;
  }

  for (int j = 0; j < 3; j++) {
    ApduTestArray[j] = spiLecture[j];
  }
  ApduRespLen = spiLecture[2] + 1;

  return 0;
}
/*******************************************************************************
**
** Function         SpiLayerComm_readAtpFromFile
**
** Description      Reads the ATP previously stored in a file.
**
** Parameters       none.
**
** Returns          void.
**
*******************************************************************************/
void SpiLayerComm_readAtpFromFile(char *atp_path) {
  FTLOGD("%s : Enter ", __func__);
  FILE *atp_file = fopen(atp_path, "rb");
  struct stat st;

  if (stat(atp_path, &st) < 0) {
    FTLOGE("Error reading ATP file.");
  }

  char atpArray[st.st_size];
  fread(atpArray, st.st_size, 1, atp_file);
  // Check if error occurs
  if (ferror(atp_file)) {
    FTLOGE("An error occurred.");
  }

  // Set-up the ATP into the corresponding struct
  Atp_setAtp(atpArray);
}

/*******************************************************************************
**
** Function         SpiLayerComm_writeTpdu
**
** Description      Writes the specified TPDU to the SPI interface.
**
** Parameters       cmdTpdu The TPDU to be written.
**
** Returns          The number of bytes written if everything went well, -1 if
**                  an error occurred.
**
*******************************************************************************/

int SpiLayerComm_writeTpdu(Tpdu *cmdTpdu) {
  int txBufferLength;
  char txBuffer[TPDU_MAX_LENGTH];
  FTLOGD("%s : Enter ", __func__);
  // Build the tx buffer to allocate the array of bytes to be sent
  switch (ATP.checksumType) {
    case LRC:
      txBufferLength = TPDU_PROLOGUE_LENGTH + cmdTpdu->len + TPDU_LRC_LENGTH;
      break;
    case CRC:
      txBufferLength = TPDU_PROLOGUE_LENGTH + cmdTpdu->len + TPDU_CRC_LENGTH;
      break;
  }

  // Copy the array of bytes to be sent from the cmdTpdu struct
  if (Tpdu_toByteArray(cmdTpdu, txBuffer) < 0) {
    return -1;
  }

  // Send the txBuffer through SPI
  if (SpiLayerDriver_write(txBuffer, txBufferLength) != txBufferLength) {
    FTLOGE("Error writing a TPDU through the spi");
    return -1;
  }

  return txBufferLength;
}

/*******************************************************************************
**
** Function         SpiLayerComm_waitForResponse
**
** Description      Waits for a TPDU response to be available on the
**                  SPI interface.
**
** Parameters       respTpdu The buffer where to store the TDPU.
**                  nBwt The maximum number of BWT to wait for the response.
**
** Returns          0 if the response is available and the header could be read
**                  -2 if no response received before the timeout
**                  -1 otherwise.
**
*******************************************************************************/

int SpiLayerComm_waitForResponse(Tpdu *respTpdu, int nBwt) {
  char pollingRxByte;
  struct timeval startTime;
  struct timeval currentTime;

  FTLOGD("Waiting for TPDU response (nBwt = %d).", nBwt);

  // Initialize the timeout mechanism if the BWT is under a given threshold.
  bool isTimeoutRequired = false;
  unsigned int maxWaitingTime = 0;
  if (ATP.bwt < BWT_THRESHOlD) {
    // Enable and init the timeout mechanism
    isTimeoutRequired = true;
    maxWaitingTime = ATP.bwt * nBwt;
    FTLOGD("Maximum waiting time = %d", maxWaitingTime);
    gettimeofday(&startTime, 0);
  }

  // Start the polling mechanism
  while (true) {
    // Wait between each polling sequence
    // nanosleep(pollInterval);
    // nanosleep((const struct timespec[]){{0, 5000}}, NULL);
    usleep(1000);
    // pollInterval = 1;
    // ms_sleep(pollInterval);

    // Read the slave response by sending three null bytes
    if (SpiLayerDriver_read(&pollingRxByte, 1) != 1) {
      FTLOGE("Error reading a valid NAD from the slave.");
      return -1;
    }

    // Look for a start of valid frame
    if (pollingRxByte == NAD_SLAVE_TO_HOST) {
      FTLOGI("Start of valid frame detected");
      break;
    }

    // Check the timeout status (if required)
    if (isTimeoutRequired) {
      gettimeofday(&currentTime, 0);
      unsigned int elapsedTimeInMs =
          Utils_getElapsedTimeInMs(startTime, currentTime);
      if (elapsedTimeInMs > maxWaitingTime) {
        FTLOGE("BWT timed out after %d ms before receiving a valid NAD",
               elapsedTimeInMs);
        return -2;
      }
    }
  }

  // If the start of frame has been received continue reading the pending part
  // of the epilogue (PCB and LEN).
  char buffer[2];
  if (SpiLayerDriver_read(buffer, 2) != 2) {
    return -1;
  }

  // Save the prologue read into the tpduRx
  respTpdu->nad = pollingRxByte;
  respTpdu->pcb = buffer[0];
  respTpdu->len = (uint8_t)buffer[1];

  return 0;
}

/*******************************************************************************
**
** Function         SpiLayerComm_readTpdu
**
** Description      Reads the pending bytes of the response
**                  (data information and crc fields).
**
** Parameters       respTpdu The buffer where to store the response.
**
** Returns          0 if everything went well, -1 otherwise.
**
*******************************************************************************/

int SpiLayerComm_readTpdu(Tpdu *respTpdu) {
  int pendingBytes;
  unsigned int i;
  // Set the number of bytes to be read.
  switch (ATP.checksumType) {
    case LRC:
      pendingBytes = respTpdu->len + TPDU_LRC_LENGTH;
      break;
    case CRC:
      pendingBytes = respTpdu->len + TPDU_CRC_LENGTH;
      break;
  }

  // Read and store them in a buffer.
  char rxBuffer[pendingBytes];
  int bytesRead;

  bytesRead = SpiLayerDriver_read(rxBuffer, pendingBytes);

  // Check if the amount of bytesRead matches with the expected
  if (bytesRead != pendingBytes) {
    FTLOGE("Tpdu bytes read does not match the expected %d %d", bytesRead,
           pendingBytes);
    return -1;
  }

  // Save data values in respTpdu
  for (i = 0; i < respTpdu->len; i++) {
    respTpdu->data[i] = rxBuffer[i];
  }

  // Copy checksum read to its struct's position
  switch (ATP.checksumType) {
    case LRC:
      respTpdu->checksum = Tpdu_getChecksumValue(rxBuffer, respTpdu->len, LRC);
      break;
    case CRC:
      respTpdu->checksum = Tpdu_getChecksumValue(rxBuffer, respTpdu->len, CRC);
      break;
  }
  // Return the struct length
  // NAD + PCB + LEN + bytesRead (DATA + CHECKSUM).
  FTLOGI("%s : bytesRead = %d", __func__, bytesRead);
  return 3 + bytesRead;
}
