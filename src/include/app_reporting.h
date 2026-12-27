#ifndef SRC_INCLUDE_APP_REPORTING_H_
#define SRC_INCLUDE_APP_REPORTING_H_

int32_t forcedReportCb(void *arg);
void app_forcedReport(uint8_t endpoint, uint16_t claster_id, uint16_t attr_id);
void app_all_forceReporting(void *args);

/* Drop every reporting table entry restored from NV so the application
 * defaults registered in user_init() take effect (bdb_defaultReportingCfg()
 * refuses to update an entry that already exists). Implemented in
 * src/zcl/zcl_reporting.c. */
void zcl_reportingTabReset(void);

#endif /* SRC_INCLUDE_APP_REPORTING_H_ */
