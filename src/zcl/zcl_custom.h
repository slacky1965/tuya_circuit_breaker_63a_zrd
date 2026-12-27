#ifndef SRC_ZCL_ZCL_CUSTOM_H_
#define SRC_ZCL_ZCL_CUSTOM_H_

#include "app_types.h"
#include "zcl_include.h"

/*********************************************************************
 * Manufacturer-specific cluster of the circuit breaker project.
 * All attribute and command ids are local to this cluster; the
 * manufacturer code (SLACKY_MANUF_CODE) applies cluster-wide.
 *********************************************************************/

#define ZCL_CLUSTER_CUSTOM                      0xFC65

#define ZCL_ATTRID_CUSTOM_FAULT_BITMAP          0x0000  /* uint32, DP9  */
#define ZCL_ATTRID_CUSTOM_FAULT_BITMAP2         0x0001  /* uint16, DP26 */
#define ZCL_ATTRID_CUSTOM_TEMP_MODE             0x0002  /* DP17 mode     */
#define ZCL_ATTRID_CUSTOM_OVERCURRENT_MODE      0x0003  /* DP18 blk 01   */
#define ZCL_ATTRID_CUSTOM_OVERVOLTAGE_MODE      0x0004  /* DP18 blk 03   */
#define ZCL_ATTRID_CUSTOM_UNDERVOLTAGE_MODE     0x0005  /* DP18 blk 04   */
#define ZCL_ATTRID_CUSTOM_BALANCE_MODE          0x0006  /* DP18 blk 08   */
#define ZCL_ATTRID_CUSTOM_OVERCURRENT_THRESHOLD 0x0007  /* DP18 blk 01, A   */
#define ZCL_ATTRID_CUSTOM_OVERCURRENT_DELAY_MODE  0x0008 /* DP33 blk 06   */
#define ZCL_ATTRID_CUSTOM_OVERVOLTAGE_DELAY_MODE  0x0009 /* DP33 blk 04   */
#define ZCL_ATTRID_CUSTOM_UNDERVOLTAGE_DELAY_MODE 0x000A /* DP33 blk 05   */
#define ZCL_ATTRID_CUSTOM_OVERCURRENT_DELAY     0x000B  /* DP33 blk 06, 0.1 s */
#define ZCL_ATTRID_CUSTOM_OVERVOLTAGE_DELAY     0x000C  /* DP33 blk 04, 0.1 s */
#define ZCL_ATTRID_CUSTOM_UNDERVOLTAGE_DELAY    0x000D  /* DP33 blk 05, 0.1 s */
#define ZCL_ATTRID_CUSTOM_LCD_ENABLED           0x000E  /* DP101 */
#define ZCL_ATTRID_CUSTOM_OVERVOLTAGE_RECOVERY_TIME 0x000F /* DP102, s */
#define ZCL_ATTRID_CUSTOM_POWER_ON_DELAY        0x0010  /* DP104, s */
#define ZCL_ATTRID_CUSTOM_DEVICE_TAG            0x0011  /* DP19  */
#define ZCL_ATTRID_CUSTOM_MODEL_STRING          0x0012  /* DP41  */
#define ZCL_ATTRID_CUSTOM_UNKNOWN63             0x0013  /* DP63  */

#define ZCL_CMD_CUSTOM_RESET_ENERGY             0x01    /* -> DP34 */

status_t zcl_custom_register(uint8_t endpoint, uint16_t manuCode, uint8_t attrNum,
                             const zclAttrInfo_t attrTbl[], cluster_forAppCb_t cb);

#endif /* SRC_ZCL_ZCL_CUSTOM_H_ */
