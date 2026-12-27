#ifndef SRC_INCLUDE_APP_DATAPOINT_H_
#define SRC_INCLUDE_APP_DATAPOINT_H_

#include "app_types.h"

/*
 * Tuya datapoint registry for the DIN-rail smart breaker
 * (model string "JGQW01-63", PID "geabeatp").
 *
 * IDs, types and values are taken from the MCU <-> ZTU UART captures
 * (9600 8N1, frames 0x55AA ...) and cross-checked against the public
 * zigbee2mqtt converter discussion for the same device.
 *
 * Capture log: doc_local/temp/poweron_log.txt
 */

/* Tuya DP data type byte. Frame layout: dp, type, len16be, value. */
typedef enum {
    TUYA_DP_TYPE_RAW    = 0x00,
    TUYA_DP_TYPE_BOOL   = 0x01,
    TUYA_DP_TYPE_VALUE  = 0x02,
    TUYA_DP_TYPE_STRING = 0x03,
    TUYA_DP_TYPE_ENUM   = 0x04,
    TUYA_DP_TYPE_BITMAP = 0x05,
} tuya_dp_type_t;

/* DP access flags for the application side. */
#define APP_DP_ACCESS_STATE 0x01u  /* device reports this DP */
#define APP_DP_ACCESS_SET   0x02u  /* this DP can be written */

/*
 * Datapoint identifiers. Decimal values match Tuya DP numbering
 * as seen on the wire.
 */
typedef enum {
    APP_DP_ENERGY             = 1,   /* value /100, cumulative kWh      */
    APP_DP_PHASE_A_RAW        = 6,   /* raw 18B, instantaneous V/A/W/PF */
    APP_DP_FAULT_BITS         = 9,   /* bitmap, protection flags        */
    APP_DP_PREPAYMENT_SWITCH  = 11,  /* bool                            */
    APP_DP_CLEAR_ENERGY       = 12,  /* bool trigger                    */
    APP_DP_BALANCE_ENERGY     = 13,  /* value /100, remaining kWh       */
    APP_DP_ENERGY_CHARGE      = 14,  /* value /100, recharge kWh        */
    APP_DP_SWITCH_STATE       = 16,  /* bool, main relay                */
    APP_DP_TEMP_PROTECTION    = 17,  /* raw 4B, temperature threshold   */
    APP_DP_PROTECTION_LIMITS  = 18,  /* raw 16B, I/U protection blocks  */
    APP_DP_DEVICE_TAG         = 19,  /* string, "JRXLB_Protector"       */
    APP_DP_FAULT_BITS2        = 26,  /* bitmap (assumed, not observed)  */
    APP_DP_SUPPLY_FREQUENCY   = 32,  /* value /100, mains Hz            */
    APP_DP_PROTECTION_GROUP2  = 33,  /* raw 12B, semantics unknown      */
    APP_DP_RESET_TOTAL_ENERGY = 34,  /* bool trigger                    */
    APP_DP_MODEL              = 41,  /* string, "JGQW01-63"             */
    APP_DP_TEMPERATURE        = 47,  /* value /10, degC                 */
    APP_DP_POWER_ON_BEHAVIOR  = 61,  /* enum: 0 off, 1 on, 2 memory     */
    APP_DP_UNKNOWN_63         = 63,  /* raw 2B, purpose unknown         */
    APP_DP_LCD_SWITCH         = 101, /* bool                            */
    APP_DP_OVERVOL_RECOVERY   = 102, /* value, seconds                  */
    APP_DP_POWER_ON_DELAY     = 104, /* value, seconds                  */
} app_dp_id_t;

/*
 * Raw layout of APP_DP_PHASE_A_RAW (18 bytes):
 *
 *   [0..1]   unknown, observed 0x020F
 *   [2..3]   voltage,     BE uint16, unit 0.1 V
 *   [4..6]   current,     BE uint24, unit 0.001 A
 *   [7..9]   active power, BE uint24, unit 1 W
 *   [10..15] unknown, zero in captures
 *   [16]     power factor, unit 0.01
 *   [17]     unknown, zero in captures
 *
 * Raw layout of APP_DP_TEMP_PROTECTION (4 bytes) and of each
 * 4-byte block inside APP_DP_PROTECTION_LIMITS (16B) and
 * APP_DP_PROTECTION_GROUP2 (12B):
 *
 *   [0]      sub-dp type
 *   [1]      mode: 0 alarm only, 1 alarm + trip, 2 disabled
 *   [2..3]   threshold, BE uint16
 *
 * Block types observed in APP_DP_PROTECTION_LIMITS:
 *   01 over-current (A), 03 over-voltage (V), 04 under-voltage (V),
 *   08 unknown (value 30, disabled). APP_DP_TEMP_PROTECTION uses
 *   type 05 (degC). APP_DP_PROTECTION_GROUP2 holds types 06/04/05.
 */

/* Datapoint descriptor used by the generic DP dispatch code. */
typedef struct {
    uint8_t id;       /* app_dp_id_t                               */
    uint8_t type;     /* tuya_dp_type_t                            */
    uint8_t access;   /* APP_DP_ACCESS_STATE | APP_DP_ACCESS_SET   */
    uint8_t scale;    /* divider for value type, 0 = not applicable*/
    const char *name; /* stable application-side name              */
} app_dp_info_t;

/*
 * Generic registry table. Definition belongs in app_datapoint.c:
 *
 *   const app_dp_info_t app_dp_table[] = { ... };
 *   const uint8_t app_dp_table_len =
 *       sizeof(app_dp_table) / sizeof(app_dp_table[0]);
 */
extern const app_dp_info_t app_dp_table[];
extern const uint8_t      app_dp_table_len;

/* Cached raw values of protection DPs (DP17/DP18/DP33) from ES32. */
bool app_datapoint_getRaw(uint8_t dpId, const uint8_t **data, uint16_t *len);

/* Copy the cached raw DP into out and patch mode/threshold of the block
 * with the given type (4-byte [type][mode][thr16be] records). Returns false
 * when the cache is empty or the block type is absent. */
bool app_datapoint_patchBlock(uint8_t dpId, uint8_t blockType,
                              bool patchMode, uint8_t mode,
                              bool patchThr, uint16_t thr,
                              uint8_t *out, uint16_t *outLen);

/* Wrap value bytes into [dp][type][len16be][value] and send via cmd 0x04. */
void app_datapoint_sendRawDp(uint8_t dpId, uint8_t dpType, const uint8_t *value, uint16_t len);

/* Parse a Tuya DP message (dp, type, len16be, value ...) and map it
 * to the ZCL attributes. Unknown DPs are acknowledged upstream and
 * ignored here. */
void app_datapoint_handleDp(const uint8_t *data, uint16_t len);

/* Push the current OnOff state to ES32 as DP16 (cmd 0x04). */
void app_datapoint_sendSwitchState(void);

/* Re-evaluate the high-temperature alarm (idempotent). Called from the
 * 1 Hz clock tick and after every DP47/DP17 update. */
void app_datapoint_updateAlarm(void);

#endif /* SRC_INCLUDE_APP_DATAPOINT_H_ */
