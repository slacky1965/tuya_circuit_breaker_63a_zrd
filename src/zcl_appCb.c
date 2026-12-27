/********************************************************************************************************
 * @file    zcl_appCb.c
 *
 * @brief   This is the source file for zcl_appCb
 *
 * @author  Zigbee Group
 * @date    2021
 *
 * @par     Copyright (c) 2021, Telink Semiconductor (Shanghai) Co., Ltd. ("TELINK")
 *          All rights reserved.
 *
 *          Licensed under the Apache License, Version 2.0 (the "License");
 *          you may not use this file except in compliance with the License.
 *          You may obtain a copy of the License at
 *
 *              http://www.apache.org/licenses/LICENSE-2.0
 *
 *          Unless required by applicable law or agreed to in writing, software
 *          distributed under the License is distributed on an "AS IS" BASIS,
 *          WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *          See the License for the specific language governing permissions and
 *          limitations under the License.
 *
 *******************************************************************************************************/

/**********************************************************************
 * INCLUDES
 */
#include "app_circuit_breaker.h"
#include "app_datapoint.h"
#include "app_time.h"
#include "zcl_custom.h"
#include "zcl_prepayment.h"
#include "tuya_proto.h"

/**********************************************************************
 * LOCAL CONSTANTS
 */



/**********************************************************************
 * TYPEDEFS
 */


/**********************************************************************
 * LOCAL FUNCTIONS
 */
#ifdef ZCL_WRITE
static void app_zclWriteReqCmd(uint8_t epId, uint16_t clusterId, zclWriteCmd_t *pWriteReqCmd);
static void app_zclWriteRspCmd(zclWriteRspCmd_t *pWriteRspCmd);
#endif
#ifdef ZCL_REPORT
static void app_zclCfgReportCmd(uint8_t endPoint, uint16_t clusterId, zclCfgReportCmd_t *pCfgReportCmd);
static void app_zclCfgReportRspCmd(zclCfgReportRspCmd_t *pCfgReportRspCmd);
static void app_zclReportCmd(uint16_t clusterId, zclReportCmd_t *pReportCmd, aps_data_ind_t aps_data_ind);
#endif
static void app_zclDfltRspCmd(zclDefaultRspCmd_t *pDftRspCmd);
static void app_zclReadRspCmd(uint16_t clusterId, zclReadRspCmd_t *pReadRspCmd);


/**********************************************************************
 * GLOBAL VARIABLES
 */


/**********************************************************************
 * LOCAL VARIABLES
 */
#ifdef ZCL_IDENTIFY
static ev_timer_event_t *identifyTimerEvt = NULL;
#endif


/**********************************************************************
 * FUNCTIONS
 */

/*********************************************************************
 * @fn      app_zclProcessIncomingMsg
 *
 * @brief   Process ZCL Foundation incoming message.
 *
 * @param   pInMsg - pointer to the received message
 *
 * @return  None
 */
void app_zclProcessIncomingMsg(zclIncoming_t *pInHdlrMsg) {
//  printf("app_zclProcessIncomingMsg\n");

    uint16_t cluster = pInHdlrMsg->msg->indInfo.cluster_id;
    uint8_t endPoint = pInHdlrMsg->msg->indInfo.dst_ep;
    aps_data_ind_t aps_data_ind = pInHdlrMsg->msg->indInfo;

    switch(pInHdlrMsg->hdr.cmd) {
#ifdef ZCL_WRITE
        case ZCL_CMD_WRITE:
            app_zclWriteReqCmd(endPoint, pInHdlrMsg->msg->indInfo.cluster_id, pInHdlrMsg->attrCmd);
            break;
        case ZCL_CMD_WRITE_RSP:
            app_zclWriteRspCmd(pInHdlrMsg->attrCmd);
            break;
#endif
#ifdef ZCL_REPORT
        case ZCL_CMD_CONFIG_REPORT:
            app_zclCfgReportCmd(endPoint, cluster, pInHdlrMsg->attrCmd);
            break;
        case ZCL_CMD_CONFIG_REPORT_RSP:
            app_zclCfgReportRspCmd(pInHdlrMsg->attrCmd);
            break;
        case ZCL_CMD_REPORT:
            app_zclReportCmd(cluster, pInHdlrMsg->attrCmd, aps_data_ind);
            break;
#endif
        case ZCL_CMD_DEFAULT_RSP:
            app_zclDfltRspCmd(pInHdlrMsg->attrCmd);
            break;
#ifdef ZCL_READ
        case ZCL_CMD_READ_RSP:    app_zclReadRspCmd(cluster, pInHdlrMsg->attrCmd); break;
#endif
        default:
            break;
    }
}

#ifdef ZCL_WRITE
/* One deferred write for DP17/DP18/DP33 when the raw cache is empty:
 * request a full dump (0x28), apply when the cache arrives, roll the
 * attribute back to its default when ES32 stays silent (spec 6). */
typedef struct {
    bool     active;
    uint16_t clusterId;
    uint16_t attrId;
    uint8_t  data[4];
    uint8_t  dataLen;
    uint32_t startedAt;
} deferredWrite_t;

static deferredWrite_t s_deferred;

/*********************************************************************
 * @fn      app_write_restoreDefault
 *
 * @brief   Roll an attribute back to its factory default after a
 *          deferred write timed out (ES32 never delivered the DP
 *          cache within 5 s).
 *
 * @param   clusterId - cluster of the attribute being rolled back
 * @param   attrId    - attribute being rolled back
 *
 * @return  None
 */
static void app_write_restoreDefault(uint16_t clusterId, uint16_t attrId) {
    if (clusterId == ZCL_CLUSTER_MS_ELECTRICAL_MEASUREMENT) {
        if (attrId == ZCL_ATTRID_RMS_EXTREME_OVER_VOLTAGE) {
            g_zcl_msAttrs.voltage_max = DEFAULT_VOLTAGE_MAX;
        } else if (attrId == ZCL_ATTRID_RMS_EXTREME_UNDER_VOLTAGE) {
            g_zcl_msAttrs.voltage_min = DEFAULT_VOLTAGE_MIN;
        }
    } else if (clusterId == ZCL_CLUSTER_GEN_DEVICE_TEMP_CONFIG) {
        if (attrId == ZCL_ATTRID_DEV_TEMP_HIGH_THRES) {
            g_zcl_devTempAttrs.high_thres = 0;
            app_datapoint_updateAlarm();
        }
    } else if (clusterId == ZCL_CLUSTER_CUSTOM) {
        switch (attrId) {
        case ZCL_ATTRID_CUSTOM_TEMP_MODE:             g_zcl_customAttrs.temp_mode = 2; break;
        case ZCL_ATTRID_CUSTOM_OVERCURRENT_MODE:      g_zcl_customAttrs.overcurrent_mode = 2; break;
        case ZCL_ATTRID_CUSTOM_OVERVOLTAGE_MODE:      g_zcl_customAttrs.overvoltage_mode = 2; break;
        case ZCL_ATTRID_CUSTOM_UNDERVOLTAGE_MODE:     g_zcl_customAttrs.undervoltage_mode = 2; break;
        case ZCL_ATTRID_CUSTOM_BALANCE_MODE:          g_zcl_customAttrs.balance_mode = 2; break;
        case ZCL_ATTRID_CUSTOM_OVERCURRENT_THRESHOLD: g_zcl_customAttrs.overcurrent_threshold = 0; break;
        case ZCL_ATTRID_CUSTOM_OVERCURRENT_DELAY_MODE:  g_zcl_customAttrs.overcurrent_delay_mode = 2; break;
        case ZCL_ATTRID_CUSTOM_OVERVOLTAGE_DELAY_MODE:  g_zcl_customAttrs.overvoltage_delay_mode = 2; break;
        case ZCL_ATTRID_CUSTOM_UNDERVOLTAGE_DELAY_MODE: g_zcl_customAttrs.undervoltage_delay_mode = 2; break;
        case ZCL_ATTRID_CUSTOM_OVERCURRENT_DELAY:     g_zcl_customAttrs.overcurrent_delay = 0; break;
        case ZCL_ATTRID_CUSTOM_OVERVOLTAGE_DELAY:     g_zcl_customAttrs.overvoltage_delay = 0; break;
        case ZCL_ATTRID_CUSTOM_UNDERVOLTAGE_DELAY:    g_zcl_customAttrs.undervoltage_delay = 0; break;
        default: break;
        }
    }
    printf("tuya: deferred write rolled back (cluster 0x%04x attr 0x%04x)\r\n",
           clusterId, attrId);
}

/* Definitions below; both are needed by the flush state machine. */
static bool app_writeOneAttr(uint16_t clusterId, uint16_t attrId,
                             const uint8_t *data, uint8_t dataLen, bool fromDeferred);
static bool app_write_defer(uint16_t clusterId, uint16_t attrId,
                            const uint8_t *data, uint8_t dataLen, bool fromDeferred);

/*********************************************************************
 * @fn      app_write_tryFlushPending
 *
 * @brief   Deferred write state machine, called every app_task loop:
 *          applies the pending write when the DP cache arrived (after
 *          the 0x28 dump), rolls the attribute back after 5 s of
 *          ES32 silence.
 *
 * @return  None
 */
void app_write_tryFlushPending(void) {
    if (!s_deferred.active) {
        return;
    }

    if (clock_time_exceed(s_deferred.startedAt, 5 * 1000 * 1000)) {
        app_write_restoreDefault(s_deferred.clusterId, s_deferred.attrId);
        s_deferred.active = false;
        return;
    }

    /* Re-run the routing: the cache may be filled by now. */
    if (app_writeOneAttr(s_deferred.clusterId, s_deferred.attrId,
                         s_deferred.data, s_deferred.dataLen, true)) {
        s_deferred.active = false;
    }
}

/* ZCL values are little-endian; Tuya DP payloads are big-endian. */
static uint16_t wr16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t wr32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* Route one attribute write to the matching Tuya DP. Returns true when
 * the DP was sent (or the write is deferred), false on rejection. */
static bool app_writeOneAttr(uint16_t clusterId, uint16_t attrId,
                             const uint8_t *data, uint8_t dataLen, bool fromDeferred) {
    uint8_t raw[16];
    uint16_t rawLen;
    uint8_t v;

    switch (clusterId) {
    case ZCL_CLUSTER_MS_ELECTRICAL_MEASUREMENT: {
        int16_t volts;

        if (attrId != ZCL_ATTRID_RMS_EXTREME_OVER_VOLTAGE &&
            attrId != ZCL_ATTRID_RMS_EXTREME_UNDER_VOLTAGE) {
            return false;
        }
        if (dataLen < 2) {
            return false;
        }
        volts = (int16_t)wr16(data);
        if (volts < 0 || volts > 6553) {
            return false;
        }
        if (!app_datapoint_patchBlock(APP_DP_PROTECTION_LIMITS,
                (attrId == ZCL_ATTRID_RMS_EXTREME_OVER_VOLTAGE) ? 0x03 : 0x04,
                false, 0, true, (uint16_t)(volts / 10), raw, &rawLen)) {
            return app_write_defer(clusterId, attrId, data, dataLen, fromDeferred);
        }
        app_datapoint_sendRawDp(APP_DP_PROTECTION_LIMITS, TUYA_DP_TYPE_RAW, raw, rawLen);
        return true;
    }

    case ZCL_CLUSTER_GEN_ON_OFF: {
        if (attrId != ZCL_ATTRID_START_UP_ONOFF || dataLen < 1) {
            return false;
        }
        if (data[0] == 0x00) {
            v = 0;
        } else if (data[0] == 0x01) {
            v = 1;
        } else if (data[0] == 0xFF) {
            v = 2;                              /* previous value = memory */
        } else {
            return false;                       /* toggle unsupported by ES32 */
        }
        app_datapoint_sendRawDp(APP_DP_POWER_ON_BEHAVIOR, TUYA_DP_TYPE_ENUM, &v, 1);
        return true;
    }

    case ZCL_CLUSTER_GEN_DEVICE_TEMP_CONFIG: {
        uint16_t thr;

        if (attrId != ZCL_ATTRID_DEV_TEMP_HIGH_THRES || dataLen < 2) {
            return false;
        }
        thr = wr16(data);
        if (thr == 0 || thr > 200) {
            return false;
        }
        if (!app_datapoint_patchBlock(APP_DP_TEMP_PROTECTION, 0x05,
                                      false, 0, true, thr, raw, &rawLen)) {
            return app_write_defer(clusterId, attrId, data, dataLen, fromDeferred);
        }
        app_datapoint_sendRawDp(APP_DP_TEMP_PROTECTION, TUYA_DP_TYPE_RAW, raw, rawLen);
        app_datapoint_updateAlarm();
        return true;
    }

    case ZCL_CLUSTER_CUSTOM: {
        uint8_t dpId;
        uint8_t blockType = 0;
        uint32_t dpValue = 0;
        bool patchThr = false;
        bool patchMode = false;
        uint8_t mode = 0;

        switch (attrId) {
        /* modes: value 0..2 -> block mode */
        case ZCL_ATTRID_CUSTOM_TEMP_MODE:
            dpId = APP_DP_TEMP_PROTECTION; blockType = 0x05; patchMode = true; break;
        case ZCL_ATTRID_CUSTOM_OVERCURRENT_MODE:
            dpId = APP_DP_PROTECTION_LIMITS; blockType = 0x01; patchMode = true; break;
        case ZCL_ATTRID_CUSTOM_OVERVOLTAGE_MODE:
            dpId = APP_DP_PROTECTION_LIMITS; blockType = 0x03; patchMode = true; break;
        case ZCL_ATTRID_CUSTOM_UNDERVOLTAGE_MODE:
            dpId = APP_DP_PROTECTION_LIMITS; blockType = 0x04; patchMode = true; break;
        case ZCL_ATTRID_CUSTOM_BALANCE_MODE:
            dpId = APP_DP_PROTECTION_LIMITS; blockType = 0x08; patchMode = true; break;
        case ZCL_ATTRID_CUSTOM_OVERCURRENT_DELAY_MODE:
            dpId = APP_DP_PROTECTION_GROUP2; blockType = 0x06; patchMode = true; break;
        case ZCL_ATTRID_CUSTOM_OVERVOLTAGE_DELAY_MODE:
            dpId = APP_DP_PROTECTION_GROUP2; blockType = 0x04; patchMode = true; break;
        case ZCL_ATTRID_CUSTOM_UNDERVOLTAGE_DELAY_MODE:
            dpId = APP_DP_PROTECTION_GROUP2; blockType = 0x05; patchMode = true; break;
        /* thresholds -> block threshold */
        case ZCL_ATTRID_CUSTOM_OVERCURRENT_THRESHOLD:
            dpId = APP_DP_PROTECTION_LIMITS; blockType = 0x01; patchThr = true; break;
        case ZCL_ATTRID_CUSTOM_OVERCURRENT_DELAY:
            dpId = APP_DP_PROTECTION_GROUP2; blockType = 0x06; patchThr = true; break;
        case ZCL_ATTRID_CUSTOM_OVERVOLTAGE_DELAY:
            dpId = APP_DP_PROTECTION_GROUP2; blockType = 0x04; patchThr = true; break;
        case ZCL_ATTRID_CUSTOM_UNDERVOLTAGE_DELAY:
            dpId = APP_DP_PROTECTION_GROUP2; blockType = 0x05; patchThr = true; break;
        /* simple value DPs: no cache needed */
        case ZCL_ATTRID_CUSTOM_LCD_ENABLED:
            if (dataLen < 1) return false;
            v = data[0] ? 1 : 0;
            app_datapoint_sendRawDp(APP_DP_LCD_SWITCH, TUYA_DP_TYPE_BOOL, &v, 1);
            return true;
        case ZCL_ATTRID_CUSTOM_OVERVOLTAGE_RECOVERY_TIME:
            if (dataLen < 2) return false;
            dpValue = wr16(data);
            raw[0] = (uint8_t)(dpValue >> 24); raw[1] = (uint8_t)(dpValue >> 16);
            raw[2] = (uint8_t)(dpValue >> 8);  raw[3] = (uint8_t)dpValue;
            app_datapoint_sendRawDp(APP_DP_OVERVOL_RECOVERY, TUYA_DP_TYPE_VALUE, raw, 4);
            return true;
        case ZCL_ATTRID_CUSTOM_POWER_ON_DELAY:
            if (dataLen < 4) return false;
            dpValue = wr32(data);
            raw[0] = (uint8_t)(dpValue >> 24); raw[1] = (uint8_t)(dpValue >> 16);
            raw[2] = (uint8_t)(dpValue >> 8);  raw[3] = (uint8_t)dpValue;
            app_datapoint_sendRawDp(APP_DP_POWER_ON_DELAY, TUYA_DP_TYPE_VALUE, raw, 4);
            return true;
        default:
            /* No DP mapping for this attribute id: zcl_attrWrite() has
             * already answered ZCL_STA_READ_ONLY / UNSUPPORTED_ATTRIBUTE
             * before this hook runs, so this branch only skips the DP
             * send and does not touch the write response. */
            return false;
        }

        if (patchMode) {
            if (dataLen < 1 || data[0] > 2) {
                return false;
            }
            mode = data[0];
        } else {
            if (dataLen < 2) {
                return false;
            }
            dpValue = wr16(data);
            if (dpValue > 0xFFFF) {
                return false;
            }
        }

        if (!app_datapoint_patchBlock(dpId, blockType, patchMode, mode,
                                      patchThr, patchThr ? dpValue : 0,
                                      raw, &rawLen)) {
            return app_write_defer(clusterId, attrId, data, dataLen, fromDeferred);
        }
        app_datapoint_sendRawDp(dpId, TUYA_DP_TYPE_RAW, raw, rawLen);
        return true;
    }

    default:
        return false;
    }
}

static bool app_write_defer(uint16_t clusterId, uint16_t attrId,
                            const uint8_t *data, uint8_t dataLen, bool fromDeferred) {
    if (fromDeferred || dataLen > sizeof(s_deferred.data)) {
        return false;                           /* deferred retry failed: rollback path */
    }
    if (s_deferred.active) {
        printf("tuya: deferred write overwritten (cluster 0x%04x)\r\n", s_deferred.clusterId);
    }
    s_deferred.active = true;
    s_deferred.clusterId = clusterId;
    s_deferred.attrId = attrId;
    memcpy(s_deferred.data, data, dataLen);
    s_deferred.dataLen = dataLen;
    s_deferred.startedAt = clock_time();
    tuya_proto_sendDpQuery();                   /* ask ES32 for the full dump */
    printf("tuya: no DP cache, write deferred, 0x28 sent\r\n");
    return true;
}

/*********************************************************************
 * @fn      app_zclWriteReqCmd
 *
 * @brief   Handler for ZCL Write Request command. Routes every written
 *          attribute to the matching Tuya DP; the SDK has already
 *          updated the attribute and sent WriteRsp before this hook
 *          runs, so a rejection here has no effect on the response.
 *
 * @param   epId         - endpoint of the write request (unused)
 * @param   clusterId    - cluster of the written attributes
 * @param   pWriteReqCmd - parsed write request (attrList + attrData)
 *
 * @return  None
 */
static void app_zclWriteReqCmd(uint8_t epId, uint16_t clusterId, zclWriteCmd_t *pWriteReqCmd) {
    uint8_t i;

    for (i = 0; i < pWriteReqCmd->numAttr; i++) {
        zclWriteRec_t *rec = &pWriteReqCmd->attrList[i];
        uint8_t dataLen = zcl_getDataTypeLen(rec->dataType);

        if (!app_writeOneAttr(clusterId, rec->attrID, rec->attrData, dataLen, false)) {
            /* READ_ONLY attrs and unknown ids: zcl_attrWrite already
             * answered ZCL_STA_READ_ONLY / UNSUPPORTED_ATTRIBUTE. */
        }
    }
}

/*********************************************************************
 * @fn      app_zclWriteRspCmd
 *
 * @brief   Handler for ZCL Write Response command.
 *
 * @param   pInHdlrMsg - incoming message to process
 *
 * @return  None
 */
static void app_zclWriteRspCmd(zclWriteRspCmd_t *pWriteRspCmd) {
//    printf("app_zclWriteRspCmd\n");

}
#endif


/*********************************************************************
 * @fn      app_zclDfltRspCmd
 *
 * @brief   Handler for ZCL Default Response command.
 *
 * @param   pInHdlrMsg - incoming message to process
 *
 * @return  None
 */
static void app_zclDfltRspCmd(zclDefaultRspCmd_t *pDftRspCmd) {
//  printf("app_zclDfltRspCmd\n");
#ifdef ZCL_OTA
    if( (pDftRspCmd->commandID == ZCL_CMD_OTA_UPGRADE_END_REQ) &&
        (pDftRspCmd->statusCode == ZCL_STA_ABORT) ){
        if(zcl_attr_imageUpgradeStatus == IMAGE_UPGRADE_STATUS_DOWNLOAD_COMPLETE){
            ota_upgradeAbort();
        }
    }
#endif
}

#ifdef ZCL_REPORT
/*********************************************************************
 * @fn      app_zclCfgReportCmd
 *
 * @brief   Handler for ZCL Configure Report command.
 *
 * @param   pInHdlrMsg - incoming message to process
 *
 * @return  None
 */
static void app_zclCfgReportCmd(uint8_t endPoint, uint16_t clusterId, zclCfgReportCmd_t *pCfgReportCmd) {
    //printf("app_zclCfgReportCmd\r\n");
//    reportAttrTimerStop();
}

/*********************************************************************
 * @fn      app_zclCfgReportRspCmd
 *
 * @brief   Handler for ZCL Configure Report Response command.
 *
 * @param   pInHdlrMsg - incoming message to process
 *
 * @return  None
 */
static void app_zclCfgReportRspCmd(zclCfgReportRspCmd_t *pCfgReportRspCmd) {
//    printf("app_zclCfgReportRspCmd\n");

}

/*********************************************************************
 * @fn      app_zclReportCmd
 *
 * @brief   Handler for ZCL Report command.
 *
 * @param   pInHdlrMsg - incoming message to process
 *
 * @return  None
 */
static void app_zclReportCmd(uint16_t clusterId, zclReportCmd_t *pReportCmd, aps_data_ind_t aps_data_ind) {
//    printf("app_zclReportCmd\r\n");

//    uint8_t numAttr = pReportCmd->numAttr;
//    zclReport_t *attrList = pReportCmd->attrList;
//
//    uint8_t ret;
//    uint16_t addr = aps_data_ind.src_short_addr;
//
//    for (uint8_t i = 0; i < numAttr; i++) {
//        if (clusterId == ZCL_CLUSTER_MS_TEMPERATURE_MEASUREMENT &&
//                attrList[i].dataType == ZCL_DATA_TYPE_INT16 &&
//                attrList[i].attrID == ZCL_TEMPERATURE_MEASUREMENT_ATTRID_MEASUREDVALUE) {
//            int16_t temp;
//
//            temp = attrList[i].attrData[0] & 0xFF;
//            temp |= (attrList[i].attrData[1] << 8) & 0xFFFF;
//
////            printf("temp: 0x%04x\r\n", (uint16_t)temp);
//
//            ret = bind_outsise_proc(addr, clusterId);
//
//            if (ret != OUTSIDE_SRC_CLUSTER_OK) {
//                continue;
//            }
//
//            app_set_remote_temperature(temp);
//            bind_remote_update_timer();
//        }
//    }

}
#endif

#ifdef ZCL_BASIC
/*********************************************************************
 * @fn      app_basicCb
 *
 * @brief   Handler for ZCL Basic Reset command.
 *
 * @param   pAddrInfo
 * @param   cmdId
 * @param   cmdPayload
 *
 * @return  status_t
 */
status_t app_basicCb(zclIncomingAddrInfo_t *pAddrInfo, uint8_t cmdId, void *cmdPayload) {
    if(cmdId == ZCL_CMD_BASIC_RESET_FAC_DEFAULT){
        //Reset all the attributes of all its clusters to factory defaults
        //zcl_nv_attr_reset();
    }

    return ZCL_STA_SUCCESS;
}
#endif

#ifdef ZCL_IDENTIFY
int32_t app_zclIdentifyTimerCb(void *arg) {
    if(g_zcl_identifyAttrs.identifyTime <= 0){

        identifyTimerEvt = NULL;
        return -1;
    }
    g_zcl_identifyAttrs.identifyTime--;
    return 0;
}

void app_zclIdentifyTimerStop(void) {
    if(identifyTimerEvt){
        TL_ZB_TIMER_CANCEL(&identifyTimerEvt);
    }
}

/*********************************************************************
 * @fn      app_zclIdentifyCmdHandler
 *
 * @brief   Handler for ZCL Identify command. This function will set blink LED.
 *
 * @param   endpoint
 * @param   srcAddr
 * @param   identifyTime - identify time
 *
 * @return  None
 */
void app_zclIdentifyCmdHandler(uint8_t endpoint, uint16_t srcAddr, uint16_t identifyTime) {
    g_zcl_identifyAttrs.identifyTime = identifyTime;

    if(identifyTime == 0){
        app_zclIdentifyTimerStop();
    }else{
        if(!identifyTimerEvt){
            identifyTimerEvt = TL_ZB_TIMER_SCHEDULE(app_zclIdentifyTimerCb, NULL, 1000);
        }
    }
}

/*********************************************************************
 * @fn      app_zcltriggerCmdHandler
 *
 * @brief   Handler for ZCL trigger command.
 *
 * @param   pTriggerEffect
 *
 * @return  None
 */
static void app_zcltriggerCmdHandler(zcl_triggerEffect_t *pTriggerEffect) {
    uint8_t effectId = pTriggerEffect->effectId;
//  uint8_t effectVariant = pTriggerEffect->effectVariant;


    switch (effectId) {
        case IDENTIFY_EFFECT_BLINK:
            break;
        case IDENTIFY_EFFECT_BREATHE:
            break;
        case IDENTIFY_EFFECT_OKAY:
            break;
        case IDENTIFY_EFFECT_CHANNEL_CHANGE:
            break;
        case IDENTIFY_EFFECT_FINISH_EFFECT:
            break;
        case IDENTIFY_EFFECT_STOP_EFFECT:
            break;
        default:
            break;
    }
}

/*********************************************************************
 * @fn      app_identifyCb
 *
 * @brief   Handler for ZCL Identify command.
 *
 * @param   pAddrInfo
 * @param   cmdId
 * @param   cmdPayload
 *
 * @return  status_t
 */
status_t app_identifyCb(zclIncomingAddrInfo_t *pAddrInfo, uint8_t cmdId, void *cmdPayload) {
    if(pAddrInfo->dstEp == APP_ENDPOINT1){
        if(pAddrInfo->dirCluster == ZCL_FRAME_CLIENT_SERVER_DIR){
            switch(cmdId){
                case ZCL_CMD_IDENTIFY:
                    app_zclIdentifyCmdHandler(pAddrInfo->dstEp, pAddrInfo->srcAddr, ((zcl_identifyCmd_t *)cmdPayload)->identifyTime);
                    break;
                case ZCL_CMD_TRIGGER_EFFECT:
                    app_zcltriggerCmdHandler((zcl_triggerEffect_t *)cmdPayload);
                    break;
                default:
                    break;
            }
        }
    }

    return ZCL_STA_SUCCESS;
}
#endif

#ifdef ZCL_GROUP
/*********************************************************************
 * @fn      app_zclAddGroupRspCmdHandler
 *
 * @brief   Handler for ZCL add group response command.
 *
 * @param   pAddGroupRsp
 *
 * @return  None
 */
static void app_zclAddGroupRspCmdHandler(uint8_t ep, zcl_addGroupRsp_t *pAddGroupRsp) {

//    printf("app_zclAddGroupRspCmdHandler. ep: %d, status: %d, gid: %d\r\n", ep, pAddGroupRsp->status, pAddGroupRsp->groupId);
}

/*********************************************************************
 * @fn      app_zclViewGroupRspCmdHandler
 *
 * @brief   Handler for ZCL view group response command.
 *
 * @param   pViewGroupRsp
 *
 * @return  None
 */
static void app_zclViewGroupRspCmdHandler(zcl_viewGroupRsp_t *pViewGroupRsp) {

}

/*********************************************************************
 * @fn      app_zclRemoveGroupRspCmdHandler
 *
 * @brief   Handler for ZCL remove group response command.
 *
 * @param   pRemoveGroupRsp
 *
 * @return  None
 */
static void app_zclRemoveGroupRspCmdHandler(zcl_removeGroupRsp_t *pRemoveGroupRsp) {

}

/*********************************************************************
 * @fn      app_zclGetGroupMembershipRspCmdHandler
 *
 * @brief   Handler for ZCL get group membership response command.
 *
 * @param   pGetGroupMembershipRsp
 *
 * @return  None
 */
static void app_zclGetGroupMembershipRspCmdHandler(zcl_getGroupMembershipRsp_t *pGetGroupMembershipRsp) {

}

/*********************************************************************
 * @fn      app_groupCb
 *
 * @brief   Handler for ZCL Group command.
 *
 * @param   pAddrInfo
 * @param   cmdId
 * @param   cmdPayload
 *
 * @return  status_t
 */
status_t app_groupCb(zclIncomingAddrInfo_t *pAddrInfo, uint8_t cmdId, void *cmdPayload) {

//    printf("app_groupCb. ep: %d\r\n", pAddrInfo->dstEp);

	if(pAddrInfo->dstEp == APP_ENDPOINT1) {
		if(pAddrInfo->dirCluster == ZCL_FRAME_SERVER_CLIENT_DIR){
			switch(cmdId){
				case ZCL_CMD_GROUP_ADD_GROUP_RSP:
					app_zclAddGroupRspCmdHandler(pAddrInfo->dstEp, (zcl_addGroupRsp_t *)cmdPayload);
					break;
				case ZCL_CMD_GROUP_VIEW_GROUP_RSP:
					app_zclViewGroupRspCmdHandler((zcl_viewGroupRsp_t *)cmdPayload);
					break;
				case ZCL_CMD_GROUP_REMOVE_GROUP_RSP:
					app_zclRemoveGroupRspCmdHandler((zcl_removeGroupRsp_t *)cmdPayload);
					break;
				case ZCL_CMD_GROUP_GET_MEMBERSHIP_RSP:
					app_zclGetGroupMembershipRspCmdHandler((zcl_getGroupMembershipRsp_t *)cmdPayload);
					break;
				default:
					break;
			}
		}
	}

	return ZCL_STA_SUCCESS;
}
#endif	/* ZCL_GROUP */

#ifdef ZCL_SCENE
/*********************************************************************
 * @fn      app_zclAddSceneRspCmdHandler
 *
 * @brief   Handler for ZCL add scene response command.
 *
 * @param   cmdId
 * @param   pAddSceneRsp
 *
 * @return  None
 */
static void app_zclAddSceneRspCmdHandler(uint8_t cmdId, addSceneRsp_t *pAddSceneRsp) {

}

/*********************************************************************
 * @fn      app_zclViewSceneRspCmdHandler
 *
 * @brief   Handler for ZCL view scene response command.
 *
 * @param   cmdId
 * @param   pViewSceneRsp
 *
 * @return  None
 */
static void app_zclViewSceneRspCmdHandler(uint8_t cmdId, viewSceneRsp_t *pViewSceneRsp) {

}

/*********************************************************************
 * @fn      app_zclRemoveSceneRspCmdHandler
 *
 * @brief   Handler for ZCL remove scene response command.
 *
 * @param   pRemoveSceneRsp
 *
 * @return  None
 */
static void app_zclRemoveSceneRspCmdHandler(removeSceneRsp_t *pRemoveSceneRsp) {

}

/*********************************************************************
 * @fn      app_zclRemoveAllSceneRspCmdHandler
 *
 * @brief   Handler for ZCL remove all scene response command.
 *
 * @param   pRemoveAllSceneRsp
 *
 * @return  None
 */
static void app_zclRemoveAllSceneRspCmdHandler(removeAllSceneRsp_t *pRemoveAllSceneRsp) {

}

/*********************************************************************
 * @fn      app_zclStoreSceneRspCmdHandler
 *
 * @brief   Handler for ZCL store scene response command.
 *
 * @param   pStoreSceneRsp
 *
 * @return  None
 */
static void app_zclStoreSceneRspCmdHandler(storeSceneRsp_t *pStoreSceneRsp) {

}

/*********************************************************************
 * @fn      app_zclGetSceneMembershipRspCmdHandler
 *
 * @brief   Handler for ZCL get scene membership response command.
 *
 * @param   pGetSceneMembershipRsp
 *
 * @return  None
 */
static void app_zclGetSceneMembershipRspCmdHandler(getSceneMemRsp_t *pGetSceneMembershipRsp) {

}

/*********************************************************************
 * @fn      app_sceneCb
 *
 * @brief   Handler for ZCL Scene command.
 *
 * @param   pAddrInfo
 * @param   cmdId
 * @param   cmdPayload
 *
 * @return  status_t
 */
status_t app_sceneCb(zclIncomingAddrInfo_t *pAddrInfo, uint8_t cmdId, void *cmdPayload) {
	if(pAddrInfo->dstEp == APP_ENDPOINT1){
		if(pAddrInfo->dirCluster == ZCL_FRAME_SERVER_CLIENT_DIR){
			switch(cmdId){
				case ZCL_CMD_SCENE_ADD_SCENE_RSP:
				case ZCL_CMD_SCENE_ENHANCED_ADD_SCENE_RSP:
					app_zclAddSceneRspCmdHandler(cmdId, (addSceneRsp_t *)cmdPayload);
					break;
				case ZCL_CMD_SCENE_VIEW_SCENE_RSP:
				case ZCL_CMD_SCENE_ENHANCED_VIEW_SCENE_RSP:
					app_zclViewSceneRspCmdHandler(cmdId, (viewSceneRsp_t *)cmdPayload);
					break;
				case ZCL_CMD_SCENE_REMOVE_SCENE_RSP:
					app_zclRemoveSceneRspCmdHandler((removeSceneRsp_t *)cmdPayload);
					break;
				case ZCL_CMD_SCENE_REMOVE_ALL_SCENE_RSP:
					app_zclRemoveAllSceneRspCmdHandler((removeAllSceneRsp_t *)cmdPayload);
					break;
				case ZCL_CMD_SCENE_STORE_SCENE_RSP:
					app_zclStoreSceneRspCmdHandler((storeSceneRsp_t *)cmdPayload);
					break;
				case ZCL_CMD_SCENE_GET_SCENE_MEMSHIP_RSP:
					app_zclGetSceneMembershipRspCmdHandler((getSceneMemRsp_t *)cmdPayload);
					break;
				default:
					break;
			}
		}
	}

	return ZCL_STA_SUCCESS;
}
#endif	/* ZCL_SCENE */


/*********************************************************************
 * @fn      app_onOffCb
 *
 * @brief   Handler for ZCL OnOff commands. Updates the OnOff attribute
 *          state.
 *
 * @param   pAddrInfo
 * @param   cmdId
 * @param   cmdPayload
 *
 * @return  status_t
 */
status_t app_onOffCb(zclIncomingAddrInfo_t *pAddrInfo, u8 cmdId, void *cmdPayload) {

    if (pAddrInfo->dstEp == APP_ENDPOINT1) {
        switch (cmdId) {
            case ZCL_CMD_ONOFF_ON:
                g_zcl_onOffAttrs.onOff = TRUE;
                break;
            case ZCL_CMD_ONOFF_OFF:
                g_zcl_onOffAttrs.onOff = FALSE;
                break;
            case ZCL_CMD_ONOFF_TOGGLE:
                g_zcl_onOffAttrs.onOff = !g_zcl_onOffAttrs.onOff;
                break;
            default:
                break;
        }

        /* Forward the new state to the ES32 MCU over UART. */
        app_datapoint_sendSwitchState();
    }

    return ZCL_STA_SUCCESS;
}

/*********************************************************************
 * @fn      app_meteringCb
 *
 * @brief   Handler for ZCL Identify command.
 *
 * @param   pAddrInfo
 * @param   cmdId
 * @param   cmdPayload
 *
 * @return  status_t
 */
status_t app_meteringCb(zclIncomingAddrInfo_t *pAddrInfo, uint8_t cmdId, void *cmdPayload) {

//    printf("app_meteringCb\r\n");
    return ZCL_STA_SUCCESS;
}

/*********************************************************************
 * @fn      app_alarmsCb
 *
 * @brief   Alarms cluster callback (Reset/Get handled by the SDK);
 *          application side has nothing to do here.
 *
 * @param   pAddrInfo
 * @param   cmdId
 * @param   cmdPayload
 *
 * @return  status_t
 */
status_t app_alarmsCb(zclIncomingAddrInfo_t *pAddrInfo, uint8_t cmdId, void *cmdPayload) {
    (void)pAddrInfo;
    (void)cmdId;
    (void)cmdPayload;
    return ZCL_STA_SUCCESS;
}

/*********************************************************************
 * @fn      app_customCb
 *
 * @brief   Handler for the 0xFC65 cluster commands. Only reset_energy
 *          (0x01) is defined; it maps to Tuya DP34.
 *
 * @param   pAddrInfo
 * @param   cmdId
 * @param   cmdPayload - unused (no payload)
 *
 * @return  status_t
 */
status_t app_customCb(zclIncomingAddrInfo_t *pAddrInfo, uint8_t cmdId, void *cmdPayload) {
    (void)cmdPayload;

    if (pAddrInfo->dstEp == APP_ENDPOINT1 && cmdId == ZCL_CMD_CUSTOM_RESET_ENERGY) {
        app_datapoint_sendRawDp(APP_DP_RESET_TOTAL_ENERGY, TUYA_DP_TYPE_BOOL, (const uint8_t *)"\x01", 1);
    }
    return ZCL_STA_SUCCESS;
}

/*********************************************************************
 * @fn      app_prepaymentCb
 *
 * @brief   Prepayment cluster commands -> Tuya DPs:
 *          CreditAdjustment incremental -> DP14 (top-up),
 *          absolute 0 -> DP12 (clear balance), other absolute -> reject,
 *          ChangePaymentMode -> DP11 (bit1), SetLowCreditWarningLevel
 *          -> DP18 block 08 (rebuild from cache).
 *
 * @param   pAddrInfo
 * @param   cmdId
 * @param   cmdPayload - parsed structure (see zcl_prepayment.h)
 *
 * @return  status_t
 */
status_t app_prepaymentCb(zclIncomingAddrInfo_t *pAddrInfo, uint8_t cmdId, void *cmdPayload) {
    if (pAddrInfo->dstEp != APP_ENDPOINT1) {
        return ZCL_STA_SUCCESS;
    }

    switch (cmdId) {
    case ZCL_CMD_PREPAY_CREDIT_ADJUSTMENT: {
        prepayCreditAdjustment_t *cmd = (prepayCreditAdjustment_t *)cmdPayload;

        if (cmd->type == 0x00) {                    /* incremental: add credit */
            uint8_t v[4];

            v[0] = (uint8_t)(cmd->value >> 24);
            v[1] = (uint8_t)(cmd->value >> 16);
            v[2] = (uint8_t)(cmd->value >> 8);
            v[3] = (uint8_t)cmd->value;
            app_datapoint_sendRawDp(APP_DP_ENERGY_CHARGE, TUYA_DP_TYPE_VALUE, v, 4);
            return ZCL_STA_SUCCESS;
        }
        if (cmd->type == 0x01 && cmd->value == 0) { /* absolute zero: clear */
            app_datapoint_sendRawDp(APP_DP_CLEAR_ENERGY, TUYA_DP_TYPE_BOOL, (const uint8_t *)"\x01", 1);
            return ZCL_STA_SUCCESS;
        }
        return ZCL_STA_FAILURE;                    /* other absolutes unsupported */
    }
    case ZCL_CMD_PREPAY_CHANGE_PAYMENT_MODE: {
        prepayChangePaymentMode_t *cmd = (prepayChangePaymentMode_t *)cmdPayload;
        uint8_t v = (cmd->paymentControl & PREPAY_PAYMENT_CONTROL_PREPAYMENT_ENABLED) ? 1 : 0;

        app_datapoint_sendRawDp(APP_DP_PREPAYMENT_SWITCH, TUYA_DP_TYPE_BOOL, &v, 1);
        /* ES32 confirms DP11 with a 0x05 echo but never pushes it back, so
         * mirror the accepted command locally; floods remain authoritative. */
        if (v) {
            g_zcl_prepaymentAttrs.paymentControl |= PREPAY_PAYMENT_CONTROL_PREPAYMENT_ENABLED;
        } else {
            g_zcl_prepaymentAttrs.paymentControl &= (uint16_t)~PREPAY_PAYMENT_CONTROL_PREPAYMENT_ENABLED;
        }
        app_prepayment_refreshAlarmStatus();
        return ZCL_STA_SUCCESS;
    }
    case ZCL_CMD_PREPAY_SET_LOW_CREDIT_WARNING_LEVEL: {
        uint32_t level = *(uint32_t *)cmdPayload;
        uint8_t raw[16];
        uint16_t rawLen;

        if (level > 0xFFFF) {
            return ZCL_STA_FAILURE;
        }
        if (!app_datapoint_patchBlock(APP_DP_PROTECTION_LIMITS, 0x08,
                                      false, 0, true, (uint16_t)level, raw, &rawLen)) {
            printf("tuya: no DP18 cache, low credit write dropped\r\n");
            return ZCL_STA_FAILURE;
        }
        app_datapoint_sendRawDp(APP_DP_PROTECTION_LIMITS, TUYA_DP_TYPE_RAW, raw, rawLen);
        g_zcl_prepaymentAttrs.lowCreditWarning = level;
        return ZCL_STA_SUCCESS;
    }
    default:
        return ZCL_STA_UNSUP_CLUSTER_COMMAND;
    }
}

/*********************************************************************
 * @fn      app_zclReadRspCmd
 *
 * @brief   Handle Read Response; feed the Time cluster values into the
 *          local counter (app_time).
 *
 * @param   clusterId   - cluster of the response
 * @param   pReadRspCmd - parsed response payload
 *
 * @return  None
 */
static void app_zclReadRspCmd(uint16_t clusterId, zclReadRspCmd_t *pReadRspCmd) {
    uint32_t utc   = g_zcl_timeAttrs.time_utc;
    uint32_t local = g_zcl_timeAttrs.time_local;
    bool got = false;
    uint8_t i;

    if (clusterId != ZCL_CLUSTER_GEN_TIME) {
        return;
    }

    for (i = 0; i < pReadRspCmd->numAttr; i++) {
        zclReadRspStatus_t *e = &pReadRspCmd->attrList[i];
        if (e->status != ZCL_STA_SUCCESS || e->data == NULL) {
            continue;
        }
        if (e->dataType != ZCL_DATA_TYPE_UTC && e->dataType != ZCL_DATA_TYPE_UINT32) {
            continue;                           /* not a 4-byte value: skip */
        }
        if (e->attrID == ZCL_ATTRID_TIME) {
            utc = (uint32_t)e->data[0] | ((uint32_t)e->data[1] << 8) |
                  ((uint32_t)e->data[2] << 16) | ((uint32_t)e->data[3] << 24);
            got = true;
        } else if (e->attrID == ZCL_ATTRID_LOCAL_TIME) {
            local = (uint32_t)e->data[0] | ((uint32_t)e->data[1] << 8) |
                    ((uint32_t)e->data[2] << 16) | ((uint32_t)e->data[3] << 24);
            got = true;
        }
    }

    if (got) {
        if (local == 0xffffffffu) {
            local = utc;                        /* coordinator has no local time */
        }
        app_time_onReadRsp(utc, local);
    }
}


