#include "app_circuit_breaker.h"
#include "app_time.h"
#include "app_endpoint_cfg.h"
#include "app_datapoint.h"

/* ZCL epoch 2000-01-01 -> Unix epoch 1970-01-01, seconds. */
#define UNIX_TIME_CONST 946684800u

static bool s_timeSent = false;

/*********************************************************************
 * @fn      app_clockCb
 *
 * @brief   One-second tick: advance both time counters.
 *
 * @param   arg - unused
 *
 * @return  0 - repeat with the same period
 */
static int32_t app_clockCb(void *arg) {
    (void)arg;
    g_zcl_timeAttrs.time_utc++;
    g_zcl_timeAttrs.time_local++;
    app_datapoint_updateAlarm();
    return 0;
}

/*********************************************************************
 * @fn      app_time_cmdCb
 *
 * @brief   Read Time + LocalTime from the coordinator (short addr 0x0).
 *          Repeats every 10 s until the first sync, then hourly.
 *
 * @param   arg - unused
 *
 * @return  timer period in ms (0 = keep 10 s, TIMEOUT_60MIN = hourly)
 */
static int32_t app_time_cmdCb(void *arg) {
    (void)arg;

    if (zb_isDeviceJoinedNwk()) {
        epInfo_t dstEpInfo;
        zclReadCmd_t *pReadCmd;

        TL_SETSTRUCTCONTENT(dstEpInfo, 0);
        dstEpInfo.profileId = HA_PROFILE_ID;
        dstEpInfo.dstAddrMode = APS_SHORT_DSTADDR_WITHEP;
        dstEpInfo.dstEp = APP_ENDPOINT1;
        dstEpInfo.dstAddr.shortAddr = 0x0;

        pReadCmd = (zclReadCmd_t *)ev_buf_allocate(
                sizeof(zclReadCmd_t) + (sizeof(uint16_t) * 2));
        if (pReadCmd) {
            pReadCmd->numAttr = 2;
            pReadCmd->attrID[0] = ZCL_ATTRID_TIME;
            pReadCmd->attrID[1] = ZCL_ATTRID_LOCAL_TIME;

            zcl_read(APP_ENDPOINT1, &dstEpInfo, ZCL_CLUSTER_GEN_TIME,
                     MANUFACTURER_CODE_NONE, 0, 0, 0, pReadCmd);

            ev_buf_free((uint8_t *)pReadCmd);

            if (s_timeSent) {
                return TIMEOUT_60MIN;           /* synced: re-read hourly */
            }
        }
    }
    return 0;                                   /* retry in 10 s */
}

/*********************************************************************
 * @fn      app_time_onReadRsp
 *
 * @brief   Store the synchronized time and start the local tick.
 *
 * @param   utc       - UTC seconds (ZCL epoch)
 * @param   localTime - local seconds (ZCL epoch)
 *
 * @return  None
 */
void app_time_onReadRsp(uint32_t utc, uint32_t localTime) {
    g_zcl_timeAttrs.time_utc = utc;
    g_zcl_timeAttrs.time_local = localTime;

    if (!s_timeSent) {
        s_timeSent = true;
        TL_ZB_TIMER_SCHEDULE(app_clockCb, NULL, TIMEOUT_1SEC);
    }
}

/*********************************************************************
 * @fn      app_time_getUnix
 *
 * @brief   Current time in Unix epoch for the Tuya 0x24 response.
 *
 * @param   utc   - out: unix UTC
 * @param   local - out: unix local
 *
 * @return  None (both are 0 before the first sync)
 */
void app_time_getUnix(uint32_t *utc, uint32_t *local) {
    if (!s_timeSent) {
        *utc = 0;
        *local = 0;
        return;
    }
    *utc   = g_zcl_timeAttrs.time_utc + UNIX_TIME_CONST;
    *local = g_zcl_timeAttrs.time_local + UNIX_TIME_CONST;
}

/*********************************************************************
 * @fn      app_time_isSynced
 *
 * @brief   Whether the local counter has been synchronized with the
 *          coordinator at least once.
 *
 * @return  true after the first successful Time read
 */
bool app_time_isSynced(void) {
    return s_timeSent;
}

/*********************************************************************
 * @fn      app_time_init
 *
 * @brief   Schedule the first coordinator time read (10 s after boot).
 *
 * @return  None
 */
void app_time_init(void) {
    TL_ZB_TIMER_SCHEDULE(app_time_cmdCb, NULL, TIMEOUT_10SEC);
}
