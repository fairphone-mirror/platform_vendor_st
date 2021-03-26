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
#include "st_factorytest.h"

#include "st_mtktools.h"

#ifndef REGE_VALUE
// By default, measure at 3.6V. This requires VBAT >= 3.8V
#define REGE_VALUE 0x10
#endif

// #########################
// ###### Internal  #####
// #########################
static struct st_mt_state library_state;
struct st_mt_state* st_mt_g_state = &library_state;

static pthread_t event_loop_thread;

// Some states are waiting for an NFC event before unblocking the server. We add
// a timeout behavior here. returns 0 on success, 1 on warning, 2 on fatal error
static int handle_timeouts() {
  // The following states have a timeout:
  if ((st_mt_g_state->state == ST_TM_OPTIONCHECK_W84TAG) ||
      (st_mt_g_state->state == ST_FM_READDEP_W84TAG) ||
      (st_mt_g_state->state == ST_FM_CM_CE_W84READER) ||
      (st_mt_g_state->state == ST_FM_CM_HCE_W84READER)) {
    struct timespec ts;
    if (clock_gettime(CLOCK_REALTIME, &ts) != 0) {
      LOG(ERROR) << StringPrintf("clock_gettime failed: %d (%s)", errno,
                                 strerror(errno));
    }
    // Timeout is set to 60-ish seconds
    if (ts.tv_sec > (st_mt_g_state->since.tv_sec + W84_TIMEOUT)) {
      int resptype = 0;
      LOG(INFO) << StringPrintf("Timeout in state %d, going back to idle",
                                st_mt_g_state->state);

      // Return corresponding failure.
      if (st_mt_g_state->state == ST_TM_OPTIONCHECK_W84TAG) {
        resptype = MTK_NFC_TESTMODE_SETTING_RSP;
      }
      if (st_mt_g_state->state == ST_FM_READDEP_W84TAG) {
        resptype = MTK_NFC_FM_READ_DEP_TEST_RSP;
      }
      if (st_mt_g_state->state == ST_FM_CM_CE_W84READER) {
        resptype = 0;
      }
      if (st_mt_g_state->state == ST_FM_CM_HCE_W84READER) {
        resptype = 0;
      }

      if (st_mt_glue_resetmode() != 0) {
        return 2;
      }

      // if (resptype) {
      //     return reply_failure(resptype);
      // }
    }
  }

  return 0;
}

void st_mt_event_loop() {
  int ret;

  ret = pthread_mutex_lock(&st_mt_g_state->mtx);
  if (ret != 0) {
    LOG(ERROR) << StringPrintf("Error while locking mutex: %s", strerror(ret));
    return;
  }

  do {
    struct timespec ts;
    int pres_check_timeout = 0;

    // We wake up every 200ms; this is the timer for presence check.
    if (clock_gettime(CLOCK_REALTIME, &ts) != 0) {
      LOG(ERROR) << StringPrintf("clock_gettime failed: %d (%s)", errno,
                                 strerror(errno));
    }
    {
      ts.tv_nsec += 200000000;
      if (ts.tv_nsec >= 1000000000) {
        ts.tv_sec += 1;
        ts.tv_nsec -= 1000000000;
      }
    }
    ret =
        pthread_cond_timedwait(&st_mt_g_state->cond, &st_mt_g_state->mtx, &ts);
    if ((ret != 0) && (ret != ETIMEDOUT)) {
      LOG(ERROR) << StringPrintf("Error while waiting for cond: %s",
                                 strerror(ret));
      break;
    }
    if (ret == ETIMEDOUT) {
      pres_check_timeout = 1;
    }

    // events here; only if there is a client, otherwise just continue waiting..
    if (1) {
      ret = handle_timeouts();
      if (ret > 0) {
        LOG(ERROR) << StringPrintf("Problem while processing timeout (%s)",
                                   (ret == 1) ? "continue" : "abord");
        if (ret == 2) {
          break;
        }
      }

      ret = st_mt_glue_handle_events(pres_check_timeout);
      if (ret > 0) {
        LOG(ERROR) << StringPrintf("Problem while processing NFC event (%s)",
                                   (ret == 1) ? "continue" : "abord");
        if (ret == 2) {
          break;
        }
      }

#if 0
            // now check if we have anything to do -- we are holding the mutex
            if (st_mt_g_state->recv_msg) {
                // pop the message
                struct mtk_msg_hdr * m = st_mt_g_state->recv_msg;
                st_mt_g_state->recv_msg = NULL;

                LOG(INFO) << StringPrintf("%s: picked next message (%d)", __FUNCTION__, le_to_h_32(m->cmd_le));

                // signal the condition in case the server handler was waiting to push another message
                (void)pthread_cond_broadcast(&st_mt_g_state->cond);

                // process it
                ret = process_client_message(m);
                free(m);
                if (ret > 0) {
                    LOG(ERROR) << StringPrintf("Problem while processing a client message (%s)", (ret == 1) ? "continue" : "abord");
                    if (ret == 2) {
                        break;
                    }
                }
            }
#endif
    }

  } while (st_mt_g_state->exiting == 0);

  (void)pthread_mutex_unlock(&st_mt_g_state->mtx);

  return;
}

// Process events when NFC is opened
static void* event_loop_fct(void* arg) {
  (void)(arg);
  st_mt_event_loop();
  return NULL;
}

// Signal catcher to exit
static void exit_handler(int s) {
  (void)s;
  st_mt_g_state->exiting = 1;
  (void)pthread_cond_signal(&st_mt_g_state->cond);
  // not sure we are allowed to call any trace here.
  // at least we are definitely not allowed to lock mutex.
}

// Change the state in the state machine. The mutex must be held by caller.
void st_mt_event_chstate(enum mt_state newstate) {
  LOG(INFO) << StringPrintf("State %d -> %d", st_mt_g_state->state, newstate);
  st_mt_g_state->state = newstate;
  if (clock_gettime(CLOCK_REALTIME, &st_mt_g_state->since) != 0) {
    LOG(ERROR) << StringPrintf("clock_gettime failed: %d (%s)", errno,
                               strerror(errno));
  }
}

// Initialize the library and start the loop thread.
static int lib_init() {
  int ret;

  memset(st_mt_g_state, 0, sizeof(*st_mt_g_state));

  LOG(INFO) << StringPrintf("%s: Starting", __func__);

  // Initialize the state
  ret = pthread_mutex_init(&st_mt_g_state->mtx, NULL);
  if (ret != 0) {
    LOG(ERROR) << StringPrintf("Error while initialing mutex: %s",
                               strerror(ret));
    return -1;
  }
  ret = pthread_cond_init(&st_mt_g_state->cond, NULL);
  if (ret != 0) {
    LOG(ERROR) << StringPrintf("Error while initialing condvar: %s",
                               strerror(ret));
    return -1;
  }

  st_mt_g_state->servsock = -1;
  st_mt_g_state->clisock = -1;

  // Create the event loop thread
  ret = pthread_create(&event_loop_thread, NULL, event_loop_fct, NULL);
  if (ret != 0) {
    LOG(ERROR) << StringPrintf("Failed to create event loop");
    return -1;
  }

  // Start NFC
  (void)pthread_mutex_lock(&st_mt_g_state->mtx);
  LOG(INFO) << StringPrintf("%s: initializing NFC stack", __func__);
  ret = st_mt_glue_startNFC();
  (void)pthread_mutex_unlock(&st_mt_g_state->mtx);
  if (ret != 0) {
    LOG(ERROR) << StringPrintf("NFC stack init failed");
    return -1;
  }

  return 0;
}

static int lib_fini() {
  int ret;
  void* r;

  LOG(INFO) << StringPrintf("%s: Closing", __func__);

  exit_handler(0);

  (void)st_mt_glue_stopNFC();

  ret = pthread_join(event_loop_thread, &r);
  if (ret) {
    LOG(ERROR) << StringPrintf("Warning: cannot wait for server handler: %s",
                               strerror(ret));
  }

  return 0;
}

// #########################
// ###### Public APIs  #####
// #########################
/**
 * Open and initialize the NFC chip for a test.
 * @return NFCSTATUS_t, if NFCSTATUS_FAILED the session is not opened
 *    cause: i2c/irq/nRESET/vcc issue or no FW loaded.
 */
NFCSTATUS_t ST_TestMode_open() __attribute__((visibility("default")));
NFCSTATUS_t ST_TestMode_open() {
  int ret = 0;
  LOG(INFO) << StringPrintf("%s: Enter", __func__);

  // call "svc nfc disable" here ?

  // call STFlashTool here if need ?

  ret = lib_init();

  return (ret == 0) ? NFCSTATUS_SUCCESS : NFCSTATUS_FAILED;
}

/**
 * Close the session with NFC chip so other apps can use.
 * @return NFCSTATUS_t, if NFCSTATUS_FAILED the session is not closed
 *    cause: no cause of failure defined at the moment.
 */
NFCSTATUS_t ST_TestMode_close() __attribute__((visibility("default")));
NFCSTATUS_t ST_TestMode_close() {
  int ret = 0;
  LOG(INFO) << StringPrintf("%s: Enter", __func__);
  ret = lib_fini();

  return (ret == 0) ? NFCSTATUS_SUCCESS : NFCSTATUS_FAILED;
}

/**
 * Test one SWP line
 * @param swp_line (uint8_t)  1: test SIM1. 2: test SIM2.
 * @return NFCSTATUS_t
 *    NFCSTATUS_SUCCESS : SWP initialization has been completed successfully.
 *    NFCSTATUS_FAILED  : not successful. VCC or SWP line nok with the SIM card
 * (or no SIM card)
 */
NFCSTATUS_t ST_SwpTest(uint8_t swp_line) __attribute__((visibility("default")));
NFCSTATUS_t ST_SwpTest(uint8_t swp_line) {
  tNFA_STATUS ret = NFA_STATUS_FAILED;
  LOG(INFO) << StringPrintf("%s: Enter", __func__);
  ret = st_mt_glue_test_swp((int)swp_line);

  return (ret == NFA_STATUS_OK) ? NFCSTATUS_SUCCESS : NFCSTATUS_FAILED;
}

/**
 * Antenna self test measures
 * @param phAntenna_St_Resp (phAntenna_St_Resp_t *)  Structure where the
 * collected data is written
 * @return NFCSTATUS_t
 *    NFCSTATUS_SUCCESS : command executed and data written in phAntenna_St_Resp
 *    NFCSTATUS_FAILED  : command failed, phAntenna_St_Resp not updated.
 */
NFCSTATUS_t ST_AntennaSelfTest(phAntenna_St_Resp_t* phAntenna_St_Resp /* out */)
    __attribute__((visibility("default")));
NFCSTATUS_t ST_AntennaSelfTest(
    phAntenna_St_Resp_t* phAntenna_St_Resp /* out */) {
  int ret;
  LOG(INFO) << StringPrintf("%s: Enter", __func__);

  memset(phAntenna_St_Resp, 0, sizeof(phAntenna_St_Resp_t));

  ret = st_mt_glue_test_antenna_DIAG_MEAS(
      &phAntenna_St_Resp->Diff_Amplitude, &phAntenna_St_Resp->Diff_Phase,
      &phAntenna_St_Resp->RFO1_Amplitude, &phAntenna_St_Resp->RFO1_Phase,
      &phAntenna_St_Resp->RFO2_Amplitude, &phAntenna_St_Resp->RFO2_Phase,
      &phAntenna_St_Resp->VDDRF, REGE_VALUE,
      125  // measure 125 times.
  );
  if (ret != 0) {
    return NFCSTATUS_FAILED;
  }
  LOG(INFO) << StringPrintf(
      "%s: Measured: %hx %hx, %hx %hx, %hx %hx, %hhx\n", __func__,
      phAntenna_St_Resp->Diff_Amplitude, phAntenna_St_Resp->Diff_Phase,
      phAntenna_St_Resp->RFO1_Amplitude, phAntenna_St_Resp->RFO1_Phase,
      phAntenna_St_Resp->RFO2_Amplitude, phAntenna_St_Resp->RFO2_Phase,
      phAntenna_St_Resp->VDDRF);
  return NFCSTATUS_SUCCESS;
}

static int has_read;
static void reader_cb(enum rdr_ntf_type t, enum rdr_ntf_data d, int uidlen,
                      uint8_t* uid, uint8_t discotype, uint8_t datarate) {
  (void)(uidlen);
  (void)(uid);
  (void)(discotype);
  (void)(datarate);
  LOG(INFO) << StringPrintf("%s: ntf %d %d", __func__, t, d);
  has_read++;
}

// Emulate CE on eSE during X seconds
NFCSTATUS_t ST_RW_Test(int duration) __attribute__((visibility("default")));
NFCSTATUS_t ST_RW_Test(int duration) {
  int ret;
  LOG(INFO) << StringPrintf("%s: Enter", __func__);

  has_read = 0;
  st_mt_g_state->rdr_techs.a = 1;
  st_mt_g_state->rdr_techs.b = 1;
  st_mt_g_state->rdr_techs.f = 1;
  st_mt_g_state->rdr_techs.v = 1;
  st_mt_g_state->rdr_techs.kovio = 1;

  ret = st_mt_glue_startmode(0, reader_cb, NULL, 0, NULL);
  if (ret != 0) return NFCSTATUS_FAILED;

  sleep(duration);

  return has_read ? NFCSTATUS_SUCCESS : NFCSTATUS_FAILED;
}

// Detect and read tags during X seconds. Display a message if success
NFCSTATUS_t ST_eSE_CE_Test(int duration) __attribute__((visibility("default")));
NFCSTATUS_t ST_eSE_CE_Test(int duration) {
  int ret;
  LOG(INFO) << StringPrintf("%s: Enter", __func__);

  st_mt_g_state->ce_sel = st_mt_state::CE_eSE;
  st_mt_g_state->ce_techs.a = 1;
  st_mt_g_state->ce_techs.b = 1;
  st_mt_g_state->ce_techs.f = 1;

  ret = st_mt_glue_startmode(0, NULL, NULL, 1, NULL);
  if (ret != 0) return NFCSTATUS_FAILED;

  sleep(duration);

  return NFCSTATUS_SUCCESS;
}
