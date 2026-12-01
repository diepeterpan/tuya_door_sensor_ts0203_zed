#include "app_main.h"

void fillIASAddress(epInfo_t* pdstEpInfo) {
    u16 len;
    u8 zoneState;

//    printf("fillIASAddress\r\n");

    memset((u8 *)pdstEpInfo, 0, sizeof(epInfo_t));

    zcl_getAttrVal(APP_ENDPOINT1, ZCL_CLUSTER_SS_IAS_ZONE, ZCL_ATTRID_ZONE_STATE, &len, &zoneState);

    pdstEpInfo->dstEp = APP_ENDPOINT1;
    pdstEpInfo->profileId = HA_PROFILE_ID;

    if (zoneState&ZONE_STATE_ENROLLED) { //device enrolled
        pdstEpInfo->dstAddrMode = APS_LONG_DSTADDR_WITHEP;
        zcl_getAttrVal(APP_ENDPOINT1, ZCL_CLUSTER_SS_IAS_ZONE, ZCL_ATTRID_IAS_CIE_ADDR, &len, (u8*)&pdstEpInfo->dstAddr.extAddr);
    }
    else {
        pdstEpInfo->dstAddrMode = APS_SHORT_DSTADDR_WITHEP;
        pdstEpInfo->dstAddr.shortAddr = 0x0000;
    }
}

static epInfo_t g_iasDstEpInfo;
static zoneStatusChangeNoti_t g_iasStatusChangeNoti;
static u8 g_iasRepeatCount = 0;
static ev_timer_event_t *g_iasRepeatTimer = NULL;

static s32 door_ias_repeat_cb(void *arg) {
    if (g_iasRepeatCount > 0) {
        zcl_iasZone_statusChangeNotificationCmd(APP_ENDPOINT1, &g_iasDstEpInfo, TRUE, &g_iasStatusChangeNoti);
        g_iasRepeatCount--;
        if (g_iasRepeatCount > 0) {
            return 10;
        }
    }
    g_iasRepeatTimer = NULL;
    return -1;
}

void door_ias(bool open) {

    uint16_t len;
    zcl_onOffSwitchCfgAttr_t *onoffCfgAttrs = zcl_onOffSwitchCfgAttrGet();

    if (g_iasRepeatTimer) {
        TL_ZB_TIMER_CANCEL(&g_iasRepeatTimer);
    }
    g_iasRepeatCount = 0;

    fillIASAddress(&g_iasDstEpInfo);

    zcl_getAttrVal(APP_ENDPOINT1, ZCL_CLUSTER_SS_IAS_ZONE, ZCL_ATTRID_ZONE_STATUS, &len, (u8*) &g_iasStatusChangeNoti.zoneStatus);
    zcl_getAttrVal(APP_ENDPOINT1, ZCL_CLUSTER_SS_IAS_ZONE, ZCL_ATTRID_ZONE_ID, &len, (u8*) &g_iasStatusChangeNoti.zoneId);

    if (open) {
        g_iasStatusChangeNoti.zoneStatus |= ZONE_STATUS_BIT_ALARM1;
    } else {
        g_iasStatusChangeNoti.zoneStatus &= ~ZONE_STATUS_BIT_ALARM1;
    }

    zcl_setAttrVal(APP_ENDPOINT1, ZCL_CLUSTER_SS_IAS_ZONE, ZCL_ATTRID_ZONE_STATUS, (u8*) &g_iasStatusChangeNoti.zoneStatus);
    g_iasStatusChangeNoti.extStatus = 0;
    g_iasStatusChangeNoti.delay = 0;
    g_iasStatusChangeNoti.zoneId = ZONE_TYPE_CONTACT_SWITCH;

    zcl_iasZone_statusChangeNotificationCmd(APP_ENDPOINT1, &g_iasDstEpInfo, TRUE, &g_iasStatusChangeNoti);
    if (onoffCfgAttrs->switchActions != ZCL_SWITCH_ACTION_TOGGLE) {
        g_iasRepeatCount = 3;
        g_iasRepeatTimer = TL_ZB_TIMER_SCHEDULE(door_ias_repeat_cb, NULL, 10);
    }
}
