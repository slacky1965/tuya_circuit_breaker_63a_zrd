#include "zcl_include.h"
#include "zcl_prepayment.h"
#include "app_endpoint_cfg.h"

/*********************************************************************
 * @fn      zcl_prepayment_cmdHandler
 *
 * @brief   Parse cluster commands (spec payloads, big-endian on the
 *          wire) and hand the parsed structure to the app callback.
 *
 * @param   pInMsg - incoming ZCL message
 *
 * @return  status_t
 */
static status_t zcl_prepayment_cmdHandler(zclIncoming_t *pInMsg) {
    status_t status = ZCL_STA_SUCCESS;

    switch (pInMsg->hdr.cmd) {
    case ZCL_CMD_PREPAY_CREDIT_ADJUSTMENT: {
        prepayCreditAdjustment_t cmd;

        if (pInMsg->dataLen < 5) {                    /* type (1) + value (4) */
            status = ZCL_STA_FAILURE;
            break;
        }
        cmd.type = pInMsg->pData[0];
        /* ZCL is little-endian. */
        cmd.value = (int32_t)(((uint32_t)pInMsg->pData[4] << 24) |
                              ((uint32_t)pInMsg->pData[3] << 16) |
                              ((uint32_t)pInMsg->pData[2] << 8) |
                              (uint32_t)pInMsg->pData[1]);
        if (pInMsg->clusterAppCb) {
            status = pInMsg->clusterAppCb(&pInMsg->addrInfo, pInMsg->hdr.cmd, &cmd);
        }
        break;
    }
    case ZCL_CMD_PREPAY_CHANGE_PAYMENT_MODE: {
        prepayChangePaymentMode_t cmd;

        if (pInMsg->dataLen < 2) {                    /* proposedPaymentControlConfiguration */
            status = ZCL_STA_FAILURE;
            break;
        }
        /* ZCL is little-endian. */
        cmd.paymentControl = (uint16_t)(((uint16_t)pInMsg->pData[1] << 8) | pInMsg->pData[0]);
        if (pInMsg->clusterAppCb) {
            status = pInMsg->clusterAppCb(&pInMsg->addrInfo, pInMsg->hdr.cmd, &cmd);
        }
        break;
    }
    case ZCL_CMD_PREPAY_SET_LOW_CREDIT_WARNING_LEVEL: {
        uint32_t level;

        if (pInMsg->dataLen < 4) {
            status = ZCL_STA_FAILURE;
            break;
        }
        /* ZCL is little-endian. */
        level = ((uint32_t)pInMsg->pData[3] << 24) | ((uint32_t)pInMsg->pData[2] << 16) |
                ((uint32_t)pInMsg->pData[1] << 8) | (uint32_t)pInMsg->pData[0];
        if (pInMsg->clusterAppCb) {
            status = pInMsg->clusterAppCb(&pInMsg->addrInfo, pInMsg->hdr.cmd, &level);
        }
        break;
    }
    default:
        status = ZCL_STA_UNSUP_CLUSTER_COMMAND;
        break;
    }
    return status;
}

/*********************************************************************
 * @fn      zcl_prepayment_register
 *
 * @brief   Register the Smart Energy Prepayment cluster (SDK
 *          registration wrapper).
 *
 * @param   endpoint - endpoint id
 * @param   manuCode - manufacturer code (MANUFACTURER_CODE_NONE)
 * @param   attrNum  - number of attributes
 * @param   attrTbl  - attribute table
 * @param   cb       - cluster application callback
 *
 * @return  status_t
 */
status_t zcl_prepayment_register(uint8_t endpoint, uint16_t manuCode, uint8_t attrNum,
                                 const zclAttrInfo_t attrTbl[], cluster_forAppCb_t cb) {
    return zcl_registerCluster(endpoint, ZCL_CLUSTER_SE_PREPAYMENT, manuCode, attrNum,
                               attrTbl, zcl_prepayment_cmdHandler, cb);
}

/*********************************************************************
 * @fn      app_prepayment_refreshAlarmStatus
 *
 * @brief   Mirror the credit state into PrepaymentAlarmStatus:
 *          bit0 = Low Credit (balance below the warning level),
 *          bit8 = Disconnected Supply Due to Credit (balance 0 with
 *          prepayment enabled).
 *
 * @return  None
 */
void app_prepayment_refreshAlarmStatus(void) {
    extern zcl_prepaymentAttr_t g_zcl_prepaymentAttrs; /* defined in app_endpoint_cfg.c */

    if (g_zcl_prepaymentAttrs.creditRemaining < (int32_t)g_zcl_prepaymentAttrs.lowCreditWarning) {
        g_zcl_prepaymentAttrs.alarmStatus |= 0x0001;
    } else {
        g_zcl_prepaymentAttrs.alarmStatus &= (uint16_t)~0x0001;
    }
    if ((g_zcl_prepaymentAttrs.paymentControl & PREPAY_PAYMENT_CONTROL_PREPAYMENT_ENABLED) &&
        g_zcl_prepaymentAttrs.creditRemaining <= 0) {
        g_zcl_prepaymentAttrs.alarmStatus |= 0x0100;
    } else {
        g_zcl_prepaymentAttrs.alarmStatus &= (uint16_t)~0x0100;
    }
}
