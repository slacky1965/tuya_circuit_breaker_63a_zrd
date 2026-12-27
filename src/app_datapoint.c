#include "app_circuit_breaker.h"
#include "app_datapoint.h"
#include "app_endpoint_cfg.h"
#include "app_time.h"
#include "tuya_proto.h"
#include "zcl_custom.h"
#include "zcl_prepayment.h"

/*
 * Tuya DP registry and DP -> ZCL attribute mapping.
 * Wire format of one DP entry: dp, type, len16be, value[len].
 */

const app_dp_info_t app_dp_table[] = {
    { APP_DP_ENERGY,             TUYA_DP_TYPE_VALUE,  APP_DP_ACCESS_STATE, 100, "energy"             },
    { APP_DP_PHASE_A_RAW,        TUYA_DP_TYPE_RAW,    APP_DP_ACCESS_STATE, 0,   "phase_a_raw"        },
    { APP_DP_FAULT_BITS,         TUYA_DP_TYPE_BITMAP, APP_DP_ACCESS_STATE, 0,   "fault_bits"         },
    { APP_DP_PREPAYMENT_SWITCH,  TUYA_DP_TYPE_BOOL,   APP_DP_ACCESS_STATE, 0,   "prepayment_switch"  },
    { APP_DP_CLEAR_ENERGY,       TUYA_DP_TYPE_BOOL,   APP_DP_ACCESS_SET,   0,   "clear_energy"       },
    { APP_DP_BALANCE_ENERGY,     TUYA_DP_TYPE_VALUE,  APP_DP_ACCESS_STATE, 100, "balance_energy"     },
    { APP_DP_ENERGY_CHARGE,      TUYA_DP_TYPE_VALUE,  APP_DP_ACCESS_SET,   100, "energy_charge"      },
    { APP_DP_SWITCH_STATE,       TUYA_DP_TYPE_BOOL,   APP_DP_ACCESS_STATE | APP_DP_ACCESS_SET, 0, "switch_state" },
    { APP_DP_TEMP_PROTECTION,    TUYA_DP_TYPE_RAW,    APP_DP_ACCESS_STATE, 0,   "temp_protection"    },
    { APP_DP_PROTECTION_LIMITS,  TUYA_DP_TYPE_RAW,    APP_DP_ACCESS_STATE, 0,   "protection_limits"  },
    { APP_DP_DEVICE_TAG,         TUYA_DP_TYPE_STRING, APP_DP_ACCESS_STATE, 0,   "device_tag"         },
    { APP_DP_FAULT_BITS2,        TUYA_DP_TYPE_BITMAP, APP_DP_ACCESS_STATE, 0,   "fault_bits2"        },
    { APP_DP_SUPPLY_FREQUENCY,   TUYA_DP_TYPE_VALUE,  APP_DP_ACCESS_STATE, 100, "supply_frequency"   },
    { APP_DP_PROTECTION_GROUP2,  TUYA_DP_TYPE_RAW,    APP_DP_ACCESS_STATE, 0,   "protection_group2"  },
    { APP_DP_RESET_TOTAL_ENERGY, TUYA_DP_TYPE_BOOL,   APP_DP_ACCESS_SET,   0,   "reset_total_energy" },
    { APP_DP_MODEL,              TUYA_DP_TYPE_STRING, APP_DP_ACCESS_STATE, 0,   "model"              },
    { APP_DP_TEMPERATURE,        TUYA_DP_TYPE_VALUE,  APP_DP_ACCESS_STATE, 10,  "temperature"        },
    { APP_DP_POWER_ON_BEHAVIOR,  TUYA_DP_TYPE_ENUM,   APP_DP_ACCESS_SET,   0,   "power_on_behavior"  },
    { APP_DP_UNKNOWN_63,         TUYA_DP_TYPE_RAW,    APP_DP_ACCESS_STATE, 0,   "unknown_63"         },
    { APP_DP_LCD_SWITCH,         TUYA_DP_TYPE_BOOL,   APP_DP_ACCESS_SET,   0,   "lcd_switch"         },
    { APP_DP_OVERVOL_RECOVERY,   TUYA_DP_TYPE_VALUE,  APP_DP_ACCESS_SET,   0,   "overvol_recovery"   },
    { APP_DP_POWER_ON_DELAY,     TUYA_DP_TYPE_VALUE,  APP_DP_ACCESS_SET,   0,   "power_on_delay"     },
};

const uint8_t app_dp_table_len =
    sizeof(app_dp_table) / sizeof(app_dp_table[0]);

/* DP17 mode: 0 alarm only, 1 alarm + trip, 2 disabled. */
static uint8_t s_dp17Mode = 2;

/* Previous fault bitmaps for rising-edge alarm events. */
static uint32_t s_prevFaultBits = 0;
static uint32_t s_prevFault2Bits = 0;

/* Last raw payloads of the protection DPs, filled from ES32 reports. */
typedef struct {
    uint8_t  dpId;
    uint8_t  data[16];
    uint16_t len;
    bool     valid;
} dpCacheEntry_t;

static dpCacheEntry_t s_dpCache[3] = {
    { .dpId = APP_DP_TEMP_PROTECTION },
    { .dpId = APP_DP_PROTECTION_LIMITS },
    { .dpId = APP_DP_PROTECTION_GROUP2 },
};

/*********************************************************************
 * @fn      cacheFind
 *
 * @brief   Find the cache entry registered for a DP id.
 *
 * @param   dpId - DP id (app_dp_id_t)
 *
 * @return  pointer to the entry, or NULL when the DP is not cached
 */
static dpCacheEntry_t *cacheFind(uint8_t dpId) {
    uint8_t i;
    for (i = 0; i < 3; i++) {
        if (s_dpCache[i].dpId == dpId) {
            return &s_dpCache[i];
        }
    }
    return NULL;
}

/*********************************************************************
 * @fn      cachePut
 *
 * @brief   Store the latest raw payload of a protection DP.
 *
 * @param   dpId - DP id (app_dp_id_t)
 * @param   v    - value bytes
 * @param   len  - value length, max 16 bytes
 *
 * @return  None
 */
static void cachePut(uint8_t dpId, const uint8_t *v, uint16_t len) {
    dpCacheEntry_t *c = cacheFind(dpId);
    if (!c || len > sizeof(c->data)) {
        return;
    }
    memcpy(c->data, v, len);
    c->len = len;
    c->valid = true;
}

/* DeviceTempAlarmMask bit1: high temperature alarm (ZCL R8). */
#define DEV_TEMP_ALARM_HIGH 0x02u

/*********************************************************************
 * @fn      be32
 *
 * @brief   Read a big-endian uint32.
 *
 * @param   p - pointer to 4 bytes
 *
 * @return  decoded value
 */
static uint32_t be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  | (uint32_t)p[3];
}

/*********************************************************************
 * @fn      dp_temp_to_degC
 *
 * @brief   Convert a signed 0.1 degC Tuya value to whole degC,
 *          rounding half away from zero and clamping to INT16 range.
 *
 * @param   raw - DP47 payload as big-endian uint32
 *
 * @return  temperature in whole degC
 */
static int16_t dp_temp_to_degC(uint32_t raw) {
    int32_t t = (int32_t)raw;                /* 0.1 degC, signed */
    int32_t c;

    if (t > 1000000) {
        t = 1000000;                        /* clamp raw value: no int32 overflow below */
    } else if (t < -1000000) {
        t = -1000000;
    }
    if (t >= 0) {
        c = (t + 5) / 10;                   /* round half away from zero */
    } else {
        c = -((5 - t) / 10);
    }
    if (c > 32767) {
        c = 32767;
    } else if (c < -32768) {
        c = -32768;
    }
    return (int16_t)c;
}

/*********************************************************************
 * @fn      app_datapoint_sendAlarm
 *
 * @brief   Send an Alarms cluster notification (Alarm command) to the
 *          bound client via the SDK helper, then log the event in the
 *          SDK alarm table so AlarmCount tracks the table contents.
 *
 * @param   clusterId - cluster that generated the alarm
 * @param   code      - alarm code within that cluster's code space
 *
 * @return  None
 */
static void app_datapoint_sendAlarm(uint16_t clusterId, uint8_t code) {
    epInfo_t dstEpInfo;
    alarm_t alarm;
    uint32_t utc;
    uint32_t local;
    uint8_t i;

    TL_SETSTRUCTCONTENT(dstEpInfo, 0);
    dstEpInfo.profileId = HA_PROFILE_ID;
    dstEpInfo.dstAddrMode = APS_DSTADDR_EP_NOTPRESETNT;
    alarm.alarmCode = code;
    alarm.clusterId = clusterId;
    zcl_alarm_alarmCmd(APP_ENDPOINT1, &dstEpInfo, TRUE, &alarm);

    /* Log the event (UTC is 0 until the first Time sync). */
    app_time_getUnix(&utc, &local);
    zcl_alarm_AddAlarmTab(APP_ENDPOINT1, code, clusterId, utc);

    /* AlarmCount = number of entries currently in the alarm table. */
    zcl_attr_alarmCount = 0;
    for (i = 0; i < ZCL_ALARM_TABLE_NUM; i++) {
        if (g_zcl_alarmTab[i].used) {
            zcl_attr_alarmCount++;
        }
    }
}

/* Rising-edge detector for the overheat alarm (spec: Alarm code 0x01 of
 * the Device Temperature cluster, dwell point 0 = immediate). */
static bool s_overheatPrev = false;

/*********************************************************************
 * @fn      app_datapoint_updateAlarm
 *
 * @brief   Evaluate the high-temperature alarm against the DP17
 *          threshold, update ALARM_MASK and emit the overheat alarm
 *          event on the rising edge.
 *
 * @return  None
 */
void app_datapoint_updateAlarm(void) {
    bool active = false;

    if (!(s_dp17Mode == 2 || g_zcl_devTempAttrs.high_thres == 0)) {
        active = ((int32_t)g_zcl_devTempAttrs.cur_temp >= (int32_t)g_zcl_devTempAttrs.high_thres);
    }

    if (active) {
        g_zcl_devTempAttrs.alarm_mask |= DEV_TEMP_ALARM_HIGH;
    } else {
        g_zcl_devTempAttrs.alarm_mask &= (uint8_t)~DEV_TEMP_ALARM_HIGH;
    }

    if (active && !s_overheatPrev) {
        app_datapoint_sendAlarm(0x0002, 0x01);    /* DeviceTemperature: too high */
    }
    s_overheatPrev = active;
}

/*********************************************************************
 * @fn      app_datapoint_applyOne
 *
 * @brief   Map a single DP value onto the ZCL attributes.
 *
 * @param   id   - DP id (app_dp_id_t)
 * @param   v    - value bytes
 * @param   vlen - value length
 *
 * @return  None
 */
static void app_datapoint_applyOne(uint8_t id, const uint8_t *v, uint16_t vlen) {
    switch (id) {
    case APP_DP_SWITCH_STATE:
        if (vlen >= 1) {
            g_zcl_onOffAttrs.onOff = v[0] ? TRUE : FALSE;
        }
        break;

    case APP_DP_ENERGY:
        if (vlen == 4) {
            g_zcl_seAttrs.cur_sum_delivered = be32(v);
        }
        break;

    case APP_DP_PHASE_A_RAW:
        if (vlen >= 10) {
            uint16_t mv = (uint16_t)(((uint16_t)v[2] << 8) | v[3]);   /* 0.1 V */
            uint32_t ma = ((uint32_t)v[4] << 16) | ((uint32_t)v[5] << 8) | v[6];
            uint32_t w  = ((uint32_t)v[7] << 16) | ((uint32_t)v[8] << 8) | v[9];
            g_zcl_msAttrs.voltage = mv;
            g_zcl_msAttrs.current = (uint16_t)(ma / 10u);             /* 0.01 A units (divisor 100) */
            g_zcl_msAttrs.power = (w > 32767u) ? 32767 : (int16_t)w;  /* W     */
            if (vlen >= 17) {
                g_zcl_msAttrs.power_factor = (int8_t)v[16];  /* PF, 0.01 units */
            }
        }
        break;

    case APP_DP_SUPPLY_FREQUENCY:
        if (vlen == 4) {
            g_zcl_msAttrs.freq = (uint16_t)be32(v);                   /* 0.01 Hz */
        }
        break;

    case APP_DP_TEMPERATURE:
        if (vlen == 4) {
            g_zcl_devTempAttrs.cur_temp = dp_temp_to_degC(be32(v));  /* DP47 is 0.1 degC -> whole degC */
            app_datapoint_updateAlarm();
        }
        break;

    case APP_DP_TEMP_PROTECTION:
        if (vlen == 4) {
            uint32_t thr;
            s_dp17Mode = v[1];
            g_zcl_customAttrs.temp_mode = v[1];  /* ZCL mirror of the DP17 mode */
            thr = (uint32_t)(((uint16_t)v[2] << 8) | v[3]);                /* whole degC */
            g_zcl_devTempAttrs.high_thres = (thr > 0x7FFFu) ? 0x7FFF : (int16_t)thr;
            app_datapoint_updateAlarm();
        }
        break;

    case APP_DP_POWER_ON_BEHAVIOR:
        if (vlen >= 1 && v[0] <= 2) {
            static const uint8_t startupOf[3] = {0x00, 0x01, 0xFF};
            g_zcl_onOffAttrs.startUpOnOff = startupOf[v[0]];
        }
        break;

    case APP_DP_PREPAYMENT_SWITCH:
        if (vlen >= 1) {
            if (v[0]) {
                g_zcl_prepaymentAttrs.paymentControl |= PREPAY_PAYMENT_CONTROL_PREPAYMENT_ENABLED;
            } else {
                g_zcl_prepaymentAttrs.paymentControl &= (uint16_t)~PREPAY_PAYMENT_CONTROL_PREPAYMENT_ENABLED;
            }
            app_prepayment_refreshAlarmStatus();
        }
        break;

    case APP_DP_BALANCE_ENERGY:
        if (vlen == 4) {
            g_zcl_prepaymentAttrs.creditRemaining = (int32_t)be32(v);
            app_prepayment_refreshAlarmStatus();
        }
        break;

    case APP_DP_PROTECTION_LIMITS:
        if (vlen >= 16) {
            uint16_t off;

            for (off = 0; off + 4 <= vlen; off += 4) {
                uint16_t thr = (uint16_t)(((uint16_t)v[off + 2] << 8) | v[off + 3]);

                switch (v[off]) {
                case 0x01:
                    g_zcl_customAttrs.overcurrent_threshold = thr;
                    g_zcl_customAttrs.overcurrent_mode = v[off + 1];
                    break;
                case 0x03:
                    g_zcl_msAttrs.voltage_max = (int16_t)(thr * 10);   /* RMSExtremeOverVoltage */
                    g_zcl_customAttrs.overvoltage_mode = v[off + 1];
                    break;
                case 0x04:
                    g_zcl_msAttrs.voltage_min = (int16_t)(thr * 10);   /* RMSExtremeUnderVoltage */
                    g_zcl_customAttrs.undervoltage_mode = v[off + 1];
                    break;
                case 0x08:
                    g_zcl_prepaymentAttrs.lowCreditWarning = thr;
                    g_zcl_customAttrs.balance_mode = v[off + 1];
                    app_prepayment_refreshAlarmStatus();
                    break;
                default:
                    break;
                }
            }
        }
        break;

    case APP_DP_PROTECTION_GROUP2:
        if (vlen >= 12) {
            uint16_t off;

            for (off = 0; off + 4 <= vlen; off += 4) {
                uint16_t thr = (uint16_t)(((uint16_t)v[off + 2] << 8) | v[off + 3]);

                switch (v[off]) {
                case 0x04:
                    g_zcl_customAttrs.overvoltage_delay = thr;
                    g_zcl_customAttrs.overvoltage_delay_mode = v[off + 1];
                    break;
                case 0x05:
                    g_zcl_customAttrs.undervoltage_delay = thr;
                    g_zcl_customAttrs.undervoltage_delay_mode = v[off + 1];
                    break;
                case 0x06:
                    g_zcl_customAttrs.overcurrent_delay = thr;
                    g_zcl_customAttrs.overcurrent_delay_mode = v[off + 1];
                    break;
                default:
                    break;
                }
            }
        }
        break;

    case APP_DP_FAULT_BITS: {
        uint32_t bits = 0;
        uint32_t risen;
        uint8_t  i;

        if (vlen < 1 || vlen > 4) {
            break;
        }
        for (i = 0; i < vlen; i++) {
            bits = (bits << 8) | v[i];          /* big-endian bitmap */
        }
        risen = bits & ~s_prevFaultBits;
        s_prevFaultBits = bits;
        g_zcl_customAttrs.fault_bitmap = bits;
        app_prepayment_refreshAlarmStatus();

        for (i = 0; i < 32 && risen; i++) {
            if (risen & (1u << i)) {
                if (i == 15) {
                    app_datapoint_sendAlarm(ZCL_CLUSTER_SE_PREPAYMENT, 0x00); /* Low Credit */
                } else if (i == 16) {
                    app_datapoint_sendAlarm(ZCL_CLUSTER_SE_PREPAYMENT, 0x01); /* No Credit  */
                } else {
                    app_datapoint_sendAlarm(ZCL_CLUSTER_CUSTOM, (uint8_t)i);
                }
                risen &= ~(1u << i);
            }
        }
        break;
    }

    case APP_DP_FAULT_BITS2: {
        uint32_t bits = 0;
        uint32_t risen;
        uint8_t  i;

        if (vlen < 1 || vlen > 2) {
            break;
        }
        for (i = 0; i < vlen; i++) {
            bits = (bits << 8) | v[i];
        }
        risen = bits & ~s_prevFault2Bits;
        s_prevFault2Bits = bits;
        g_zcl_customAttrs.fault_bitmap2 = (uint16_t)bits;

        for (i = 0; i < 16 && risen; i++) {
            if (risen & (1u << i)) {
                app_datapoint_sendAlarm(ZCL_CLUSTER_CUSTOM, (uint8_t)(0x40 + i));
                risen &= ~(1u << i);
            }
        }
        break;
    }

    case APP_DP_DEVICE_TAG:
        if (vlen >= 1) {
            uint8_t n = (vlen > ZCL_BASIC_MAX_LENGTH - 1) ? (ZCL_BASIC_MAX_LENGTH - 1) : (uint8_t)vlen;

            g_zcl_customAttrs.device_tag[0] = n; /* ZCL char string: length byte */
            memcpy(&g_zcl_customAttrs.device_tag[1], v, n);
        }
        break;

    case APP_DP_MODEL:
        if (vlen >= 1) {
            uint8_t n = (vlen > ZCL_BASIC_MAX_LENGTH - 1) ? (ZCL_BASIC_MAX_LENGTH - 1) : (uint8_t)vlen;

            g_zcl_customAttrs.model_string[0] = n;
            memcpy(&g_zcl_customAttrs.model_string[1], v, n);
        }
        break;

    case APP_DP_UNKNOWN_63:
        if (vlen >= 1) {
            uint8_t n = (vlen > sizeof(g_zcl_customAttrs.unknown63) - 1) ? (uint8_t)(sizeof(g_zcl_customAttrs.unknown63) - 1) : (uint8_t)vlen;

            g_zcl_customAttrs.unknown63[0] = n; /* ZCL octet string: length byte */
            memcpy(&g_zcl_customAttrs.unknown63[1], v, n);
        }
        break;

    case APP_DP_LCD_SWITCH:
        if (vlen >= 1) {
            g_zcl_customAttrs.lcd_enabled = v[0] ? TRUE : FALSE;
        }
        break;

    case APP_DP_OVERVOL_RECOVERY:
        if (vlen == 4) {
            g_zcl_customAttrs.overvoltage_recovery_time = (uint16_t)be32(v);
        }
        break;

    case APP_DP_POWER_ON_DELAY:
        if (vlen == 4) {
            g_zcl_customAttrs.power_on_delay = be32(v);
        }
        break;

    default:
        /* Acknowledged upstream, intentionally not mapped (3 DPs). */
        printf("tuya: dp %d ignored (len %d)\r\n", id, vlen);
        break;
    }
}

/*********************************************************************
 * @fn      app_datapoint_handleDp
 *
 * @brief   Walk a Tuya DP message and apply every well-formed entry.
 *
 * @param   data - payload of cmd 0x06/0x05
 * @param   len  - payload length
 *
 * @return  None
 */
void app_datapoint_handleDp(const uint8_t *data, uint16_t len) {
    uint16_t off = 0;

    while (off + 4 <= len) {
        uint8_t  id   = data[off];
        uint16_t vlen = (uint16_t)(((uint16_t)data[off + 2] << 8) | data[off + 3]);
        if (off + 4 + vlen > len) {
            break;                              /* malformed tail */
        }
        app_datapoint_applyOne(id, &data[off + 4], vlen);
        if (id == APP_DP_TEMP_PROTECTION || id == APP_DP_PROTECTION_LIMITS ||
            id == APP_DP_PROTECTION_GROUP2) {
            cachePut(id, &data[off + 4], vlen);
        }
        off = (uint16_t)(off + 4 + vlen);
    }
}

/*********************************************************************
 * @fn      app_datapoint_sendSwitchState
 *
 * @brief   Build DP16 (bool) from the OnOff attribute and queue it to
 *          ES32 as cmd 0x04.
 *
 * @return  None
 */
void app_datapoint_sendSwitchState(void) {
    uint8_t dp[5];

    dp[0] = (uint8_t)APP_DP_SWITCH_STATE;
    dp[1] = TUYA_DP_TYPE_BOOL;
    dp[2] = 0;
    dp[3] = 1;
    dp[4] = g_zcl_onOffAttrs.onOff ? 1 : 0;

    tuya_proto_sendDpSet(dp, 5);
}

/*********************************************************************
 * @fn      app_datapoint_getRaw
 *
 * @brief   Return the cached raw payload of a protection DP.
 *
 * @param   dpId - DP id (app_dp_id_t)
 * @param   data - receives a pointer to the cached bytes
 * @param   len  - receives the cached payload length
 *
 * @return  true when a valid cache entry exists
 */
bool app_datapoint_getRaw(uint8_t dpId, const uint8_t **data, uint16_t *len) {
    dpCacheEntry_t *c = cacheFind(dpId);
    if (!c || !c->valid) {
        return false;
    }
    *data = c->data;
    *len = c->len;
    return true;
}

/*********************************************************************
 * @fn      app_datapoint_patchBlock
 *
 * @brief   Copy the cached raw DP into out and patch mode/threshold of
 *          the block with the given type (4-byte [type][mode][thr16be]
 *          records), preserving the block order.
 *
 * @param   dpId      - DP id (app_dp_id_t)
 * @param   blockType - sub-dp type of the record to patch
 * @param   patchMode - patch the mode byte when true
 * @param   mode      - new mode byte
 * @param   patchThr  - patch the threshold when true
 * @param   thr       - new threshold (uint16, stored big-endian)
 * @param   out       - destination buffer for the patched payload
 * @param   outLen    - receives the patched payload length
 *
 * @return  true on success; false when the cache is empty or the
 *          block type is absent
 */
bool app_datapoint_patchBlock(uint8_t dpId, uint8_t blockType,
                              bool patchMode, uint8_t mode,
                              bool patchThr, uint16_t thr,
                              uint8_t *out, uint16_t *outLen) {
    const uint8_t *src;
    uint16_t n;
    uint16_t off;

    if (!app_datapoint_getRaw(dpId, &src, &n)) {
        return false;
    }
    memcpy(out, src, n);
    *outLen = n;

    for (off = 0; off + 4 <= n; off += 4) {
        if (out[off] == blockType) {
            if (patchMode) {
                out[off + 1] = mode;
            }
            if (patchThr) {
                out[off + 2] = (uint8_t)(thr >> 8);
                out[off + 3] = (uint8_t)thr;
            }
            return true;
        }
    }
    return false;
}

/*********************************************************************
 * @fn      app_datapoint_sendRawDp
 *
 * @brief   Wrap value bytes into [dp][type][len16be][value] and send
 *          via cmd 0x04.
 *
 * @param   dpId   - DP id
 * @param   dpType - tuya_dp_type_t
 * @param   value  - value bytes
 * @param   len    - value length, max 16 bytes
 *
 * @return  None
 */
void app_datapoint_sendRawDp(uint8_t dpId, uint8_t dpType, const uint8_t *value, uint16_t len) {
    uint8_t buf[4 + 16];

    if (len > 16) {
        printf("tuya: dp%d payload too long (%d)\r\n", dpId, len);
        return;
    }
    buf[0] = dpId;
    buf[1] = dpType;
    buf[2] = (uint8_t)(len >> 8);
    buf[3] = (uint8_t)len;
    memcpy(&buf[4], value, len);
    tuya_proto_sendDpSet(buf, (uint16_t)(4 + len));
}
