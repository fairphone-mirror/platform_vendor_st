/** ----------------------------------------------------------------------
 *
 * Copyright (C) 2016 ST Microelectronics S.A.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 *
 ----------------------------------------------------------------------*/

#ifndef FT_COMMON_H
#define FT_COMMON_H

#include "st_mtktools.h"

#define FTPRINT(...) LOG(INFO) << StringPrintf(__VA_ARGS__);

#define FTLOGD(...) LOG(INFO) << StringPrintf(__VA_ARGS__);

#define FTLOGI(...) LOG(INFO) << StringPrintf(__VA_ARGS__);

#define FTLOGE(...) LOG(ERROR) << StringPrintf(__VA_ARGS__);

#define FTLOGHEX(dir, buf, len)                                       \
  {                                                                   \
    char logmsg[755] __attribute__((aligned(32))); /* 250 bytes max*/ \
    int logcount;                                                     \
    int _len = (len);                                                 \
    if (_len > 250) _len = 250;                                       \
    sprintf(logmsg, "%4.4s", dir);                                    \
    for (logcount = 0; logcount < _len; logcount++) {                 \
      sprintf(&logmsg[4 + 3 * logcount], "%02X ", buf[logcount]);     \
    }                                                                 \
    LOG(INFO) << StringPrintf("%s\n", logmsg);                        \
  }

#define FT_STATUS_OK 1
#define FT_STATUS_KO 2
#define FT_STATUS_TIMEOUT 4

#define MAX_BUFFER_SIZE 300

#endif /* FT_COMMON_H */
