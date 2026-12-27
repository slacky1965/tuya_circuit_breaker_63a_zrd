#ifndef SRC_ZCL_ZCL_PREPAYMENT_H_
#define SRC_ZCL_ZCL_PREPAYMENT_H_

#include "app_types.h"
#include "zcl_include.h"

/*********************************************************************
 * Smart Energy Prepayment cluster (0x0705), ZCL spec chapter 10.8.
 * Maps to Tuya DP11 (switch), DP13 (balance), DP14 (top-up),
 * DP12 (clear) and DP18 block 08 (low credit threshold).
 *********************************************************************/

#define ZCL_CLUSTER_SE_PREPAYMENT                     0x0705

#define ZCL_ATTRID_PAYMENT_CONTROL_CONFIGURATION      0x0000  /* map16, R  */
#define ZCL_ATTRID_CREDIT_REMAINING                   0x0001  /* int32, R  */
#define ZCL_ATTRID_LOW_CREDIT_WARNING                 0x0031  /* uint32, R */
#define ZCL_ATTRID_PREPAYMENT_ALARM_STATUS            0x0400  /* map16, R  */

#define ZCL_CMD_PREPAY_CREDIT_ADJUSTMENT              0x05
#define ZCL_CMD_PREPAY_CHANGE_PAYMENT_MODE            0x06
#define ZCL_CMD_PREPAY_SET_LOW_CREDIT_WARNING_LEVEL   0x09

/* Prepayment Enabled bit of PaymentControlConfiguration (spec table 10-146). */
#define PREPAY_PAYMENT_CONTROL_PREPAYMENT_ENABLED     0x0002

/* Parsed payloads passed to app_prepaymentCb. */
typedef struct {
    uint8_t  type;      /* 0x00 incremental, 0x01 absolute */
    int32_t  value;
} prepayCreditAdjustment_t;

typedef struct {
    uint16_t paymentControl;    /* ProposedPaymentControlConfiguration */
} prepayChangePaymentMode_t;

status_t zcl_prepayment_register(uint8_t endpoint, uint16_t manuCode, uint8_t attrNum,
                                 const zclAttrInfo_t attrTbl[], cluster_forAppCb_t cb);

void app_prepayment_refreshAlarmStatus(void);

#endif /* SRC_ZCL_ZCL_PREPAYMENT_H_ */
