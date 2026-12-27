#include "app_circuit_breaker.h"
#include "zcl_custom.h"
#include "zcl_prepayment.h"

#ifndef ZCL_BASIC_MFG_NAME
#define ZCL_BASIC_MFG_NAME     		{6,'T','E','L','I','N','K'}
#endif
#ifndef ZCL_BASIC_MODEL_ID
#define ZCL_BASIC_MODEL_ID	   		{8,'T','L','S','R','8','2','x','x'}
#endif
#ifndef ZCL_BASIC_SW_BUILD_ID
#define ZCL_BASIC_SW_BUILD_ID     	{10,'0','1','2','2','0','5','2','0','1','7'}
#endif

#define R               ACCESS_CONTROL_READ
#define RW              ACCESS_CONTROL_READ | ACCESS_CONTROL_WRITE
#define RR              ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE
#define RWR             ACCESS_CONTROL_READ | ACCESS_CONTROL_WRITE | ACCESS_CONTROL_REPORTABLE

#define ZCL_UINT8       ZCL_DATA_TYPE_UINT8
#define ZCL_UINT16      ZCL_DATA_TYPE_UINT16
#define ZCL_UINT24      ZCL_DATA_TYPE_UINT24
#define ZCL_UINT32      ZCL_DATA_TYPE_UINT32
#define ZCL_UINT48      ZCL_DATA_TYPE_UINT48
#define ZCL_INT8        ZCL_DATA_TYPE_INT8
#define ZCL_INT16       ZCL_DATA_TYPE_INT16
#define ZCL_INT32       ZCL_DATA_TYPE_INT32
#define ZCL_ENUM8       ZCL_DATA_TYPE_ENUM8
#define ZCL_ENUM16      ZCL_DATA_TYPE_ENUM16
#define ZCL_BITMAP8     ZCL_DATA_TYPE_BITMAP8
#define ZCL_BITMAP16    ZCL_DATA_TYPE_BITMAP16
#define ZCL_BITMAP32    ZCL_DATA_TYPE_BITMAP32
#define ZCL_BOOLEAN     ZCL_DATA_TYPE_BOOLEAN
#define ZCL_CHAR_STR    ZCL_DATA_TYPE_CHAR_STR
#define ZCL_OCTET_STR   ZCL_DATA_TYPE_OCTET_STR
#define ZCL_UTC         ZCL_DATA_TYPE_UTC
#define ZCL_IEEE_ADDR   ZCL_DATA_TYPE_IEEE_ADDR

/**
 *  @brief Definition for Incoming cluster / Sever Cluster
 */
const uint16_t app_ep1_inClusterList[] = {
    ZCL_CLUSTER_GEN_BASIC,
    ZCL_CLUSTER_GEN_IDENTIFY,
#ifdef ZCL_GROUP
    ZCL_CLUSTER_GEN_GROUPS,
#endif
#ifdef ZCL_SCENE
    ZCL_CLUSTER_GEN_SCENES,
#endif
#ifdef ZCL_ZLL_COMMISSIONING
    ZCL_CLUSTER_TOUCHLINK_COMMISSIONING,
#endif
#ifdef ZCL_POLL_CTRL
    ZCL_CLUSTER_GEN_POLL_CONTROL,
#endif
#ifdef ZCL_ON_OFF
    ZCL_CLUSTER_GEN_ON_OFF,
#endif
    ZCL_CLUSTER_SE_METERING,
    ZCL_CLUSTER_MS_ELECTRICAL_MEASUREMENT,
#ifdef ZCL_DEV_TEMPERATURE_CFG
    ZCL_CLUSTER_GEN_DEVICE_TEMP_CONFIG,
#endif
#ifdef ZCL_TIME
    ZCL_CLUSTER_GEN_TIME,
#endif
    ZCL_CLUSTER_SE_PREPAYMENT,
    ZCL_CLUSTER_CUSTOM,
    ZCL_CLUSTER_GEN_ALARMS,
};

/**
 *  @brief Definition for Outgoing cluster / Client Cluster
 */
const uint16_t app_ep1_outClusterList[] = {
#ifdef ZCL_ON_OFF
    ZCL_CLUSTER_GEN_ON_OFF,
#endif
#ifdef ZCL_OTA
    ZCL_CLUSTER_OTA,
#endif
};

/**
 *  @brief Definition for Server cluster number and Client cluster number
 */
#define APP_EP1_IN_CLUSTER_NUM      (sizeof(app_ep1_inClusterList)/sizeof(app_ep1_inClusterList[0]))
#define APP_EP1_OUT_CLUSTER_NUM     (sizeof(app_ep1_outClusterList)/sizeof(app_ep1_outClusterList[0]))

/**
 *  @brief Definition for simple description for HA profile
 */
const af_simple_descriptor_t app_ep1_simpleDesc =
{
    HA_PROFILE_ID,                          /* Application profile identifier */
    HA_DEV_ONOFF_SWITCH,                    /* Application device identifier */
    APP_ENDPOINT1,                          /* Endpoint */
    1,                                      /* Application device version */
    0,                                      /* Reserved */
    APP_EP1_IN_CLUSTER_NUM,                 /* Application input cluster count */
    APP_EP1_OUT_CLUSTER_NUM,                /* Application output cluster count */
    (uint16_t *)app_ep1_inClusterList,      /* Application input cluster list */
    (uint16_t *)app_ep1_outClusterList,     /* Application output cluster list */
};


/* Basic */
zcl_basicAttr_t g_zcl_basicAttrs =
{
    .zclVersion     = 0x03,
    .appVersion     = APP_RELEASE,
    .stackVersion   = (STACK_RELEASE|STACK_BUILD),
    .hwVersion      = HW_VERSION,
    .manuName       = ZCL_BASIC_MFG_NAME,
    .modelId        = ZCL_BASIC_MODEL_ID,
    .dateCode       = ZCL_BASIC_DATE_CODE,
    .powerSource    = POWER_SOURCE_MAINS_1_PHASE,
    .swBuildId      = ZCL_BASIC_SW_BUILD_ID,
    .deviceEnable   = TRUE,
};

uint8_t zclVersionServer;

const zclAttrInfo_t basic_attrTbl[] =
{
    { ZCL_ATTRID_BASIC_ZCL_VER,             ZCL_UINT8,      R,  (uint8_t*)&g_zcl_basicAttrs.zclVersion      },
    { ZCL_ATTRID_BASIC_APP_VER,             ZCL_UINT8,      R,  (uint8_t*)&g_zcl_basicAttrs.appVersion      },
    { ZCL_ATTRID_BASIC_STACK_VER,           ZCL_UINT8,      R,  (uint8_t*)&g_zcl_basicAttrs.stackVersion    },
    { ZCL_ATTRID_BASIC_HW_VER,              ZCL_UINT8,      R,  (uint8_t*)&g_zcl_basicAttrs.hwVersion       },
    { ZCL_ATTRID_BASIC_MFR_NAME,            ZCL_CHAR_STR,   R,  (uint8_t*)g_zcl_basicAttrs.manuName         },
    { ZCL_ATTRID_BASIC_MODEL_ID,            ZCL_CHAR_STR,   R,  (uint8_t*)g_zcl_basicAttrs.modelId          },
    { ZCL_ATTRID_BASIC_DATE_CODE,           ZCL_CHAR_STR,   R,  (uint8_t*)g_zcl_basicAttrs.dateCode         },
    { ZCL_ATTRID_BASIC_POWER_SOURCE,        ZCL_ENUM8,      R,  (uint8_t*)&g_zcl_basicAttrs.powerSource     },
    { ZCL_ATTRID_BASIC_DEV_ENABLED,         ZCL_BOOLEAN,    RW, (uint8_t*)&g_zcl_basicAttrs.deviceEnable    },
    { ZCL_ATTRID_BASIC_SW_BUILD_ID,         ZCL_CHAR_STR,   R,  (uint8_t*)&g_zcl_basicAttrs.swBuildId       },

    { ZCL_ATTRID_GLOBAL_CLUSTER_REVISION,   ZCL_UINT16,     R,  (uint8_t*)&zcl_attr_global_clusterRevision  },
};

#define ZCL_BASIC_ATTR_NUM    sizeof(basic_attrTbl) / sizeof(zclAttrInfo_t)

uint8_t zclVersionServer;

const zclAttrInfo_t version_attrTbl[] =
{
    { ZCL_ATTRID_BASIC_ZCL_VER,             ZCL_UINT8,      R,  (uint8_t*)&zclVersionServer                 },

    { ZCL_ATTRID_GLOBAL_CLUSTER_REVISION,   ZCL_UINT16,     R,  (uint8_t*)&zcl_attr_global_clusterRevision  },
};

#define ZCL_BASIC_SERVER_ATTR_NUM    sizeof(version_attrTbl) / sizeof(zclAttrInfo_t)


/* Identify */
zcl_identifyAttr_t g_zcl_identifyAttrs =
{
    .identifyTime   = 0x0000,
};

const zclAttrInfo_t identify_attrTbl[] =
{
    { ZCL_ATTRID_IDENTIFY_TIME,             ZCL_UINT16,     RW, (uint8_t*)&g_zcl_identifyAttrs.identifyTime },

    { ZCL_ATTRID_GLOBAL_CLUSTER_REVISION,   ZCL_UINT16,     R,  (uint8_t*)&zcl_attr_global_clusterRevision  },
};

#define ZCL_IDENTIFY_ATTR_NUM    sizeof(identify_attrTbl) / sizeof(zclAttrInfo_t)

#ifdef ZCL_GROUP
/* Group */
zcl_groupAttr_t g_zcl_groupAttrs =
{
    .nameSupport = 0
};

const zclAttrInfo_t group1_attrTbl[] =
{
    { ZCL_ATTRID_GROUP_NAME_SUPPORT,        ZCL_BITMAP8,    R,  (uint8_t*)&g_zcl_groupAttrs.nameSupport     },

    { ZCL_ATTRID_GLOBAL_CLUSTER_REVISION,   ZCL_UINT16,     R,  (uint8_t*)&zcl_attr_global_clusterRevision  },
};

#define ZCL_GROUP1_ATTR_NUM    sizeof(group1_attrTbl) / sizeof(zclAttrInfo_t)

#endif

#ifdef ZCL_SCENE
/* Scene */
zcl_sceneAttr_t g_zcl_sceneAttrs =
{
    .sceneCount     = 0,
    .currentScene   = 0,
    .currentGroup   = 0x0000,
    .sceneValid     = FALSE,
    .nameSupport    = 0,
};

const zclAttrInfo_t scene1_attrTbl[] = {
    { ZCL_ATTRID_SCENE_SCENE_COUNT,         ZCL_UINT8,    R,  (uint8_t*)&g_zcl_sceneAttrs.sceneCount     },
    { ZCL_ATTRID_SCENE_CURRENT_SCENE,       ZCL_UINT8,    R,  (uint8_t*)&g_zcl_sceneAttrs.currentScene   },
    { ZCL_ATTRID_SCENE_CURRENT_GROUP,       ZCL_UINT16,   R,  (uint8_t*)&g_zcl_sceneAttrs.currentGroup   },
    { ZCL_ATTRID_SCENE_SCENE_VALID,         ZCL_BOOLEAN,  R,  (uint8_t*)&g_zcl_sceneAttrs.sceneValid     },
    { ZCL_ATTRID_SCENE_NAME_SUPPORT,        ZCL_BITMAP8,  R,  (uint8_t*)&g_zcl_sceneAttrs.nameSupport    },

    { ZCL_ATTRID_GLOBAL_CLUSTER_REVISION,   ZCL_UINT16,   R,  (uint8_t*)&zcl_attr_global_clusterRevision},
};

#define ZCL_SCENE1_ATTR_NUM   sizeof(scene1_attrTbl) / sizeof(zclAttrInfo_t)

#endif

#ifdef ZCL_ON_OFF

/* On/Off */
zcl_onOffAttr_t g_zcl_onOffAttrs = {
    //
    .onOff              = 0x00,
    .globalSceneControl = 1,
    .onTime             = 0x0000,
    .offWaitTime        = 0x0000,
    .startUpOnOff       = ZCL_START_UP_ONOFF_SET_ONOFF_TO_OFF,
};

const zclAttrInfo_t onOff1_attrTbl[] = {
    { ZCL_ATTRID_ONOFF,                     ZCL_BOOLEAN,    RR,     (uint8_t*)&g_zcl_onOffAttrs.onOff               },
    { ZCL_ATTRID_GLOBAL_SCENE_CONTROL,      ZCL_BOOLEAN,    R,      (uint8_t*)&g_zcl_onOffAttrs.globalSceneControl  },
    { ZCL_ATTRID_ON_TIME,                   ZCL_UINT16,     RW,     (uint8_t*)&g_zcl_onOffAttrs.onTime              },
    { ZCL_ATTRID_OFF_WAIT_TIME,             ZCL_UINT16,     RW,     (uint8_t*)&g_zcl_onOffAttrs.offWaitTime         },
    { ZCL_ATTRID_START_UP_ONOFF,            ZCL_ENUM8,      RWR,    (uint8_t*)&g_zcl_onOffAttrs.startUpOnOff        },

    { ZCL_ATTRID_GLOBAL_CLUSTER_REVISION,   ZCL_UINT16,     R,      (uint8_t*)&zcl_attr_global_clusterRevision      },
};

#define ZCL_ONOFF1_ATTR_NUM   sizeof(onOff1_attrTbl) / sizeof(zclAttrInfo_t)

#endif //ZCL_ON_OFF

zcl_seAttr_t g_zcl_seAttrs = {
    .unit_of_measure = 0x00,                                        // kWh
    .multiplier = 1,
    .divisor = 100,
    .summation_formatting = 0xFA,                                   // bit7 - 1, bit6-bit3 - 15, bit2-bit0 - 2 (b11111010)
    .status = 0,
    .device_type = 0,                                               // 0 - Electric Metering
};

const zclAttrInfo_t se_attrTbl[] = {
    {ZCL_ATTRID_CURRENT_SUMMATION_DELIVERD,         ZCL_UINT48,     RR, (uint8_t*)&g_zcl_seAttrs.cur_sum_delivered      },
    {ZCL_ATTRID_STATUS,                             ZCL_BITMAP8,    RR, (uint8_t*)&g_zcl_seAttrs.status                },
    {ZCL_ATTRID_UNIT_OF_MEASURE,                    ZCL_UINT8,      R,  (uint8_t*)&g_zcl_seAttrs.unit_of_measure        },
    {ZCL_ATTRID_SUMMATION_FORMATTING,               ZCL_BITMAP8,    R,  (uint8_t*)&g_zcl_seAttrs.summation_formatting   },
    {ZCL_ATTRID_METERING_DEVICE_TYPE,               ZCL_BITMAP8,    R,  (uint8_t*)&g_zcl_seAttrs.device_type            },
    {ZCL_ATTRID_MULTIPLIER,                         ZCL_UINT24,     RR, (uint8_t*)&g_zcl_seAttrs.multiplier             },
    {ZCL_ATTRID_DIVISOR,                            ZCL_UINT24,     RR, (uint8_t*)&g_zcl_seAttrs.divisor                },

    { ZCL_ATTRID_GLOBAL_CLUSTER_REVISION,           ZCL_UINT16,     R,  (uint8_t*)&zcl_attr_global_clusterRevision      },
};

#define ZCL_SE_ATTR_NUM    sizeof(se_attrTbl) / sizeof(zclAttrInfo_t)

zcl_msAttr_t g_zcl_msAttrs = {
    .type = 0x09,               // bit0: Active measurement (AC). bit3: Phase A measurement
    .freq = 0xffff,
    .freq_multiplier = 1,
    .freq_divisor = 100,
    .current = 0xffff,
    .current_multiplier = 1,
    .current_divisor = 100,
    .voltage = 0xffff,
    .voltage_multiplier = 1,
    .voltage_divisor = 10,
    .voltage_min = DEFAULT_VOLTAGE_MIN,
    .voltage_max = DEFAULT_VOLTAGE_MAX,
    .power = 0x8000,
    .power_multiplier = 1,
    .power_divisor = 1,
    .power_factor = 0,
};

const zclAttrInfo_t ms_attrTbl[] = {
    {ZCL_ATTRID_MEASUREMENT_TYPE,           ZCL_BITMAP32, R,    (uint8_t*)&g_zcl_msAttrs.type               },
    {ZCL_ATTRID_AC_FREQUENCY,               ZCL_UINT16,   RR,   (uint8_t*)&g_zcl_msAttrs.freq               },
    {ZCL_ATTRID_AC_FREQUENCY_MULTIPLIER,    ZCL_UINT16,   RR,   (uint8_t*)&g_zcl_msAttrs.freq_multiplier    },
    {ZCL_ATTRID_AC_FREQUENCY_DIVISOR,       ZCL_UINT16,   RR,   (uint8_t*)&g_zcl_msAttrs.freq_divisor       },
    {ZCL_ATTRID_RMS_CURRENT,                ZCL_UINT16,   RR,   (uint8_t*)&g_zcl_msAttrs.current            },
    {ZCL_ATTRID_AC_CURRENT_MULTIPLIER,      ZCL_UINT16,   RR,   (uint8_t*)&g_zcl_msAttrs.current_multiplier },
    {ZCL_ATTRID_AC_CURRENT_DIVISOR,         ZCL_UINT16,   RR,   (uint8_t*)&g_zcl_msAttrs.current_divisor    },
    {ZCL_ATTRID_RMS_VOLTAGE,                ZCL_UINT16,   RR,   (uint8_t*)&g_zcl_msAttrs.voltage            },
    {ZCL_ATTRID_AC_VOLTAGE_MULTIPLIER,      ZCL_UINT16,   RR,   (uint8_t*)&g_zcl_msAttrs.voltage_multiplier },
    {ZCL_ATTRID_AC_VOLTAGE_DIVISOR,         ZCL_UINT16,   RR,   (uint8_t*)&g_zcl_msAttrs.voltage_divisor    },
    {ZCL_ATTRID_ACTIVE_POWER,               ZCL_INT16,    RR,   (uint8_t*)&g_zcl_msAttrs.power              },
    {ZCL_ATTRID_AC_POWER_MULTIPLIER,        ZCL_UINT16,   RR,   (uint8_t*)&g_zcl_msAttrs.power_multiplier   },
    {ZCL_ATTRID_AC_POWER_DIVISOR,           ZCL_UINT16,   RR,   (uint8_t*)&g_zcl_msAttrs.power_divisor      },
    {ZCL_ATTRID_POWER_FACTOR,              ZCL_INT8,     RR,   (uint8_t*)&g_zcl_msAttrs.power_factor       },
    {ZCL_ATTRID_RMS_EXTREME_UNDER_VOLTAGE,  ZCL_INT16,    RW,   (uint8_t*)&g_zcl_msAttrs.voltage_min        },
    {ZCL_ATTRID_RMS_EXTREME_OVER_VOLTAGE,   ZCL_INT16,    RW,   (uint8_t*)&g_zcl_msAttrs.voltage_max        },

    { ZCL_ATTRID_GLOBAL_CLUSTER_REVISION,   ZCL_UINT16,   R,    (uint8_t*)&zcl_attr_global_clusterRevision  },
};

#define ZCL_MS_ATTR_NUM    sizeof(ms_attrTbl) / sizeof(zclAttrInfo_t)

/* Device Temperature Configuration cluster attributes. */
zcl_devTempAttr_t g_zcl_devTempAttrs = {
    .cur_temp   = 0,        /* whole degC */
    .high_thres = 0,        /* whole degC */
    .alarm_mask = 0,
    .high_trip  = 0,
};

const zclAttrInfo_t devTemp_attrTbl[] = {
    { ZCL_ATTRID_DEV_TEMP_CURR_TEMP,        ZCL_INT16,   RR, (uint8_t*)&g_zcl_devTempAttrs.cur_temp   },
    { ZCL_ATTRID_DEV_TEMP_HIGH_THRES,       ZCL_INT16,   RW, (uint8_t*)&g_zcl_devTempAttrs.high_thres },
    { ZCL_ATTRID_DEV_TEMP_ALARM_MASK,       ZCL_BITMAP8, RR, (uint8_t*)&g_zcl_devTempAttrs.alarm_mask },
    { ZCL_ATTRID_DEV_TEMP_HIGH_TRIP,        ZCL_UINT24,  RR, (uint8_t*)&g_zcl_devTempAttrs.high_trip  },
    { ZCL_ATTRID_GLOBAL_CLUSTER_REVISION,   ZCL_UINT16,  R,  (uint8_t*)&zcl_attr_global_clusterRevision },
};

#define ZCL_DEVTEMP_ATTR_NUM  sizeof(devTemp_attrTbl) / sizeof(zclAttrInfo_t)

/* Manufacturer-specific cluster (0xFC65) attributes. */
zcl_customAttr_t g_zcl_customAttrs = {
    .fault_bitmap = 0,
    .fault_bitmap2 = 0,
    .temp_mode = 2,
    .overcurrent_mode = 2,
    .overvoltage_mode = 2,
    .undervoltage_mode = 2,
    .balance_mode = 2,
    .overcurrent_threshold = 0,
    .overcurrent_delay_mode = 2,
    .overvoltage_delay_mode = 2,
    .undervoltage_delay_mode = 2,
    .overcurrent_delay = 0,
    .overvoltage_delay = 0,
    .undervoltage_delay = 0,
    .lcd_enabled = 0,
    .overvoltage_recovery_time = 0,
    .power_on_delay = 0,
};

const zclAttrInfo_t custom_attrTbl[] = {
    { ZCL_ATTRID_CUSTOM_FAULT_BITMAP,             ZCL_UINT32, RR,  (uint8_t*)&g_zcl_customAttrs.fault_bitmap },
    { ZCL_ATTRID_CUSTOM_FAULT_BITMAP2,            ZCL_UINT16, RR,  (uint8_t*)&g_zcl_customAttrs.fault_bitmap2 },
    { ZCL_ATTRID_CUSTOM_TEMP_MODE,                ZCL_UINT8,  RWR, (uint8_t*)&g_zcl_customAttrs.temp_mode },
    { ZCL_ATTRID_CUSTOM_OVERCURRENT_MODE,         ZCL_UINT8,  RWR, (uint8_t*)&g_zcl_customAttrs.overcurrent_mode },
    { ZCL_ATTRID_CUSTOM_OVERVOLTAGE_MODE,         ZCL_UINT8,  RWR, (uint8_t*)&g_zcl_customAttrs.overvoltage_mode },
    { ZCL_ATTRID_CUSTOM_UNDERVOLTAGE_MODE,        ZCL_UINT8,  RWR, (uint8_t*)&g_zcl_customAttrs.undervoltage_mode },
    { ZCL_ATTRID_CUSTOM_BALANCE_MODE,             ZCL_UINT8,  RWR, (uint8_t*)&g_zcl_customAttrs.balance_mode },
    { ZCL_ATTRID_CUSTOM_OVERCURRENT_THRESHOLD,    ZCL_UINT16, RWR, (uint8_t*)&g_zcl_customAttrs.overcurrent_threshold },
    { ZCL_ATTRID_CUSTOM_OVERCURRENT_DELAY_MODE,   ZCL_UINT8,  RWR, (uint8_t*)&g_zcl_customAttrs.overcurrent_delay_mode },
    { ZCL_ATTRID_CUSTOM_OVERVOLTAGE_DELAY_MODE,   ZCL_UINT8,  RWR, (uint8_t*)&g_zcl_customAttrs.overvoltage_delay_mode },
    { ZCL_ATTRID_CUSTOM_UNDERVOLTAGE_DELAY_MODE,  ZCL_UINT8,  RWR, (uint8_t*)&g_zcl_customAttrs.undervoltage_delay_mode },
    { ZCL_ATTRID_CUSTOM_OVERCURRENT_DELAY,        ZCL_UINT16, RWR, (uint8_t*)&g_zcl_customAttrs.overcurrent_delay },
    { ZCL_ATTRID_CUSTOM_OVERVOLTAGE_DELAY,        ZCL_UINT16, RWR, (uint8_t*)&g_zcl_customAttrs.overvoltage_delay },
    { ZCL_ATTRID_CUSTOM_UNDERVOLTAGE_DELAY,       ZCL_UINT16, RWR, (uint8_t*)&g_zcl_customAttrs.undervoltage_delay },
    { ZCL_ATTRID_CUSTOM_LCD_ENABLED,              ZCL_BOOLEAN, RWR, (uint8_t*)&g_zcl_customAttrs.lcd_enabled },
    { ZCL_ATTRID_CUSTOM_OVERVOLTAGE_RECOVERY_TIME, ZCL_UINT16, RWR, (uint8_t*)&g_zcl_customAttrs.overvoltage_recovery_time },
    { ZCL_ATTRID_CUSTOM_POWER_ON_DELAY,           ZCL_UINT32, RWR, (uint8_t*)&g_zcl_customAttrs.power_on_delay },
    { ZCL_ATTRID_CUSTOM_DEVICE_TAG,               ZCL_CHAR_STR, R,  (uint8_t*)g_zcl_customAttrs.device_tag },
    { ZCL_ATTRID_CUSTOM_MODEL_STRING,             ZCL_CHAR_STR, R,  (uint8_t*)g_zcl_customAttrs.model_string },
    { ZCL_ATTRID_CUSTOM_UNKNOWN63,                ZCL_OCTET_STR, R, (uint8_t*)g_zcl_customAttrs.unknown63 },
    { ZCL_ATTRID_GLOBAL_CLUSTER_REVISION,         ZCL_UINT16, R,  (uint8_t*)&zcl_attr_global_clusterRevision },
};

#define ZCL_CUSTOM_ATTR_NUM    sizeof(custom_attrTbl) / sizeof(zclAttrInfo_t)

/* Time cluster attributes. */
zcl_timeAttr_t g_zcl_timeAttrs = {
    .time_utc   = 0xffffffff,
    .time_local = 0xffffffff,
};

const zclAttrInfo_t time_attrTbl[] = {
    { ZCL_ATTRID_TIME,       ZCL_UTC,    RR, (uint8_t*)&g_zcl_timeAttrs.time_utc  },
    { ZCL_ATTRID_LOCAL_TIME, ZCL_UINT32, R,  (uint8_t*)&g_zcl_timeAttrs.time_local },
    { ZCL_ATTRID_GLOBAL_CLUSTER_REVISION, ZCL_UINT16, R, (uint8_t*)&zcl_attr_global_clusterRevision },
};

#define ZCL_TIME_ATTR_NUM    sizeof(time_attrTbl) / sizeof(zclAttrInfo_t)

/* Smart Energy Prepayment cluster (0x0705) attributes. */
zcl_prepaymentAttr_t g_zcl_prepaymentAttrs = {
    .paymentControl = 0,
    .creditRemaining = 0,
    .lowCreditWarning = 0,
    .alarmStatus = 0,
};

const zclAttrInfo_t prepayment_attrTbl[] = {
    { ZCL_ATTRID_PAYMENT_CONTROL_CONFIGURATION, ZCL_BITMAP16, R,  (uint8_t*)&g_zcl_prepaymentAttrs.paymentControl },
    { ZCL_ATTRID_CREDIT_REMAINING,              ZCL_INT32,   RR, (uint8_t*)&g_zcl_prepaymentAttrs.creditRemaining },
    { ZCL_ATTRID_LOW_CREDIT_WARNING,            ZCL_UINT32,  RR, (uint8_t*)&g_zcl_prepaymentAttrs.lowCreditWarning },
    { ZCL_ATTRID_PREPAYMENT_ALARM_STATUS,       ZCL_BITMAP16, RR, (uint8_t*)&g_zcl_prepaymentAttrs.alarmStatus },
    { ZCL_ATTRID_GLOBAL_CLUSTER_REVISION,       ZCL_UINT16,  R,  (uint8_t*)&zcl_attr_global_clusterRevision },
};

#define ZCL_PREPAYMENT_ATTR_NUM    sizeof(prepayment_attrTbl) / sizeof(zclAttrInfo_t)

/*
 * Alarms cluster attributes. The SDK definitions (alarm_attrTbl /
 * zcl_alarm_attrNum / zcl_attr_alarmCount) live in zcl_alarm_attr.c which
 * is disabled with #if 0 in this SDK, so the table is defined here like
 * every other cluster table in this file. alarm_attrNum is a macro (not a
 * const variable) because the cluster list needs a constant initializer,
 * same as every other ZCL_*_ATTR_NUM in this file. AlarmCount is
 * recomputed from the SDK alarm table (g_zcl_alarmTab): every raised
 * alarm goes through app_datapoint_sendAlarm(), which logs the event with
 * zcl_alarm_AddAlarmTab() and then recounts zcl_attr_alarmCount over the
 * used entries of that table.
 */
uint16_t zcl_attr_alarmCount = 0;

const zclAttrInfo_t alarm_attrTbl[] = {
    { ZCL_ATTRID_ALARM_COUNT,             ZCL_UINT16, R,  (uint8_t*)&zcl_attr_alarmCount },
    { ZCL_ATTRID_GLOBAL_CLUSTER_REVISION, ZCL_UINT16, R,  (uint8_t*)&zcl_attr_global_clusterRevision },
};

#define zcl_alarm_attrNum    (sizeof(alarm_attrTbl) / sizeof(zclAttrInfo_t))

/**
 *  @brief Definition for ZCL specific clusters
 */
const zcl_specClusterInfo_t g_appClusterList1[] =
{
    {ZCL_CLUSTER_GEN_BASIC,                 MANUFACTURER_CODE_NONE, ZCL_BASIC_ATTR_NUM,         basic_attrTbl,      zcl_basic_register,     app_basicCb     },
    {ZCL_CLUSTER_GEN_IDENTIFY,              MANUFACTURER_CODE_NONE, ZCL_IDENTIFY_ATTR_NUM,      identify_attrTbl,   zcl_identify_register,  app_identifyCb  },
#ifdef ZCL_GROUP
    {ZCL_CLUSTER_GEN_GROUPS,                MANUFACTURER_CODE_NONE, ZCL_GROUP1_ATTR_NUM,        group1_attrTbl,      zcl_group_register,     NULL            },
#endif
#ifdef ZCL_SCENE
    {ZCL_CLUSTER_GEN_SCENES,                MANUFACTURER_CODE_NONE, ZCL_SCENE1_ATTR_NUM,        scene1_attrTbl,      zcl_scene_register,     app_sceneCb     },
#endif
#ifdef ZCL_ON_OFF
    {ZCL_CLUSTER_GEN_ON_OFF,                MANUFACTURER_CODE_NONE, ZCL_ONOFF1_ATTR_NUM,        onOff1_attrTbl,      zcl_onOff_register,     app_onOffCb     },
#endif
    {ZCL_CLUSTER_SE_METERING,               MANUFACTURER_CODE_NONE, ZCL_SE_ATTR_NUM,            se_attrTbl,          app_zcl_metering_register,         app_meteringCb  },
    {ZCL_CLUSTER_MS_ELECTRICAL_MEASUREMENT, MANUFACTURER_CODE_NONE, ZCL_MS_ATTR_NUM,            ms_attrTbl,          zcl_electricalMeasure_register,    NULL    },
#ifdef ZCL_DEV_TEMPERATURE_CFG
    {ZCL_CLUSTER_GEN_DEVICE_TEMP_CONFIG, MANUFACTURER_CODE_NONE, ZCL_DEVTEMP_ATTR_NUM, devTemp_attrTbl, zcl_devTemperatureCfg_register, NULL},
#endif
#ifdef ZCL_TIME
    {ZCL_CLUSTER_GEN_TIME, MANUFACTURER_CODE_NONE, ZCL_TIME_ATTR_NUM, time_attrTbl, zcl_time_register, NULL},
#endif
    {ZCL_CLUSTER_SE_PREPAYMENT, MANUFACTURER_CODE_NONE, ZCL_PREPAYMENT_ATTR_NUM, prepayment_attrTbl, zcl_prepayment_register, app_prepaymentCb},
    {ZCL_CLUSTER_CUSTOM, SLACKY_MANUF_CODE, ZCL_CUSTOM_ATTR_NUM, custom_attrTbl, zcl_custom_register, app_customCb},
    {ZCL_CLUSTER_GEN_ALARMS, MANUFACTURER_CODE_NONE, zcl_alarm_attrNum, alarm_attrTbl, zcl_alarm_register, app_alarmsCb},
};

uint8_t APP_CB_CLUSTER_NUM1 = (sizeof(g_appClusterList1)/sizeof(g_appClusterList1[0]));
