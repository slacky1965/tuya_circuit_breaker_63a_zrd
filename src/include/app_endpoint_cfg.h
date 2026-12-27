#ifndef SRC_INCLUDE_APP_ENDPOINT_CFG_H_
#define SRC_INCLUDE_APP_ENDPOINT_CFG_H_

#define APP_ENDPOINT1 0x01

/**
 *  @brief Defined for basic cluster attributes
 */
typedef struct {
    uint8_t  zclVersion;
    uint8_t  appVersion;
    uint8_t  stackVersion;
    uint8_t  hwVersion;
    uint8_t  manuName[ZCL_BASIC_MAX_LENGTH];
    uint8_t  modelId[ZCL_BASIC_MAX_LENGTH];
    uint8_t  dateCode[ZCL_BASIC_MAX_LENGTH];
    uint8_t  powerSource;
    uint8_t  genDevClass;                        //attr 8
    uint8_t  genDevType;                         //attr 9
    uint8_t  deviceEnable;
    uint8_t  swBuildId[ZCL_BASIC_MAX_LENGTH];    //attr 4000
} zcl_basicAttr_t;


/**
 *  @brief Defined for identify cluster attributes
 */
typedef struct{
    uint16_t identifyTime;
}zcl_identifyAttr_t;

/**
 *  @brief Defined for group cluster attributes
 */
typedef struct{
    uint8_t  nameSupport;
}zcl_groupAttr_t;

/**
 *  @brief Defined for scene cluster attributes
 */
typedef struct{
    uint8_t   sceneCount;
    uint8_t   currentScene;
    uint8_t   nameSupport;
    bool sceneValid;
    uint16_t  currentGroup;
}zcl_sceneAttr_t;

/**
 *  @brief Defined for on/off cluster attributes
 */
typedef struct {
    uint16_t onTime;
    uint16_t offWaitTime;
    uint8_t  startUpOnOff;
    bool     onOff;
    bool     globalSceneControl;
} zcl_onOffAttr_t;

/**
 *  @brief Defined for SE metering cluster attributes
 */
typedef struct {
    uint64_t cur_sum_delivered;
    uint8_t  unit_of_measure;       // 0x00 - kWh
    uint32_t multiplier;
    uint32_t divisor;
    uint8_t  status;
    uint8_t  summation_formatting;  // Bits 0 to 2: Number of Digits to the right of the Decimal Point
                                    // Bits 3 to 6: Number of Digits to the left of the Decimal Point
                                    // Bit  7:      If set, suppress leading zeros
    uint8_t  device_type;
} zcl_seAttr_t;

/**
 *  @brief Defined for electrical measurement cluster attributes
 */
typedef struct {
    uint32_t type;
    uint16_t freq;
    uint16_t freq_multiplier;
    uint16_t freq_divisor;
    uint16_t current;
    uint16_t current_multiplier;
    uint16_t current_divisor;
    int16_t  power;
    uint16_t power_multiplier;
    uint16_t power_divisor;
    int8_t   power_factor;              /* ZCL PowerFactor 0x0510, PF * 100 */
    uint16_t voltage;
    int16_t  voltage_min;
    int16_t  voltage_max;
    uint16_t voltage_multiplier;
    uint16_t voltage_divisor;
} zcl_msAttr_t;

extern uint8_t APP_CB_CLUSTER_NUM1;
extern const zcl_specClusterInfo_t  g_appClusterList1[];
extern const af_simple_descriptor_t app_ep1_simpleDesc;

/* Attributes */
extern zcl_basicAttr_t              g_zcl_basicAttrs;
extern zcl_identifyAttr_t           g_zcl_identifyAttrs;
extern zcl_groupAttr_t              g_zcl_groupAttrs;
extern zcl_sceneAttr_t              g_zcl_sceneAttrs;
extern zcl_onOffAttr_t              g_zcl_onOffAttrs;
extern zcl_seAttr_t                 g_zcl_seAttrs;
extern zcl_msAttr_t                 g_zcl_msAttrs;

/* Device Temperature Configuration cluster (0x0002) attributes. */
typedef struct {
    int16_t  cur_temp;      /* whole degC */
    int16_t  high_thres;    /* whole degC, INT16 per ZCL and working reference */
    uint8_t  alarm_mask;
    uint32_t high_trip;     /* 0x0014 dwell trip: UINT24 per ZCL/SDK */
} zcl_devTempAttr_t;

extern zcl_devTempAttr_t g_zcl_devTempAttrs;

/* Alarms cluster (0x0009) AlarmCount attribute: number of entries
 * currently in the SDK alarm table (g_zcl_alarmTab). Defined in
 * app_endpoint_cfg.c because the SDK declaration is inside #if 0. */
extern uint16_t zcl_attr_alarmCount;

/* Manufacturer-specific cluster (0xFC65) attributes. */
typedef struct {
    uint32_t fault_bitmap;               /* DP9  */
    uint16_t fault_bitmap2;              /* DP26 */
    uint8_t  temp_mode;                  /* 0 alarm, 1 alarm+trip, 2 off */
    uint8_t  overcurrent_mode;
    uint8_t  overvoltage_mode;
    uint8_t  undervoltage_mode;
    uint8_t  balance_mode;
    uint16_t overcurrent_threshold;      /* A */
    uint8_t  overcurrent_delay_mode;
    uint8_t  overvoltage_delay_mode;
    uint8_t  undervoltage_delay_mode;
    uint16_t overcurrent_delay;          /* 0.1 s */
    uint16_t overvoltage_delay;          /* 0.1 s */
    uint16_t undervoltage_delay;         /* 0.1 s */
    uint8_t  lcd_enabled;
    uint16_t overvoltage_recovery_time;  /* s */
    uint32_t power_on_delay;             /* s */
    uint8_t  device_tag[ZCL_BASIC_MAX_LENGTH];   /* ZCL char string */
    uint8_t  model_string[ZCL_BASIC_MAX_LENGTH]; /* ZCL char string */
    uint8_t  unknown63[8];
} zcl_customAttr_t;

extern zcl_customAttr_t g_zcl_customAttrs;

/* Smart Energy Prepayment cluster (0x0705) attributes. */
typedef struct {
    uint16_t paymentControl;    /* PaymentControlConfiguration, bit1 = prepayment */
    int32_t  creditRemaining;   /* raw = kWh * 100 */
    uint32_t lowCreditWarning;
    uint16_t alarmStatus;       /* PrepaymentAlarmStatus */
} zcl_prepaymentAttr_t;

extern zcl_prepaymentAttr_t g_zcl_prepaymentAttrs;

/* Time cluster (0x000A) attributes: seconds counters in ZCL epoch
 * (2000-01-01). Incremented locally once per second after the first
 * successful read from the coordinator. */
typedef struct {
    uint32_t time_utc;
    uint32_t time_local;
} zcl_timeAttr_t;

extern zcl_timeAttr_t g_zcl_timeAttrs;

#define zcl_groupAttrsGet()         &g_zcl_groupAttrs
#define zcl_sceneAttrGet()          &g_zcl_sceneAttrs
#define zcl_onOffAttrsGet()         &g_zcl_onOffAttrs
#define zcl_seAttrsGet()            &g_zcl_seAttrs
#define zcl_msAttrsGet()            &g_zcl_msAttrs

#endif /* SRC_INCLUDE_APP_ENDPOINT_CFG_H_ */
