#include "zcl_include.h"
#include "zcl_custom.h"

/*********************************************************************
 * @fn      zcl_custom_cmdHandler
 *
 * @brief   Command handler stub for the 0xFC65 cluster. The SDK
 *          invokes it unconditionally (zcl.c), so it must exist;
 *          the cluster commands carry no payload and are dispatched
 *          straight to the application callback.
 *
 * @param   pInMsg - pointer to the incoming message
 *
 * @return  status_t
 */
static status_t zcl_custom_cmdHandler(zclIncoming_t *pInMsg) {
    if (pInMsg->clusterAppCb) {
        return pInMsg->clusterAppCb(&pInMsg->addrInfo, pInMsg->hdr.cmd, NULL);
    }
    return ZCL_STA_SUCCESS;
}

/*********************************************************************
 * @fn      zcl_custom_register
 *
 * @brief   Register the 0xFC65 cluster (SDK registration wrapper).
 *
 * @param   endpoint - endpoint id
 * @param   manuCode - manufacturer code (SLACKY_MANUF_CODE)
 * @param   attrNum  - number of attributes
 * @param   attrTbl  - attribute table
 * @param   cb       - cluster application callback
 *
 * @return  status_t
 */
status_t zcl_custom_register(uint8_t endpoint, uint16_t manuCode, uint8_t attrNum,
                             const zclAttrInfo_t attrTbl[], cluster_forAppCb_t cb) {
    return zcl_registerCluster(endpoint, ZCL_CLUSTER_CUSTOM, manuCode, attrNum,
                               attrTbl, zcl_custom_cmdHandler, cb);
}
