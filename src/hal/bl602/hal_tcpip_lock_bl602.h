#ifndef __HAL_TCPIP_LOCK_BL602_H__
#define __HAL_TCPIP_LOCK_BL602_H__

// Emulated lwIP core lock for the old BL602 SDK.
//
// The OpenBL602 SDK builds lwIP with LWIP_TCPIP_CORE_LOCKING 0, so the real
// LOCK_TCPIP_CORE() is an empty macro there, and raw-API calls (mqtt_publish,
// mqtt_client_connect, mqtt_disconnect, ...) made from our threads race with the
// tcpip thread. HAL_TCPIP_Lock() gives the same guarantee as the core lock: it
// posts a callback to the tcpip thread and keeps that thread blocked inside it
// until HAL_TCPIP_Unlock(), so nothing else in lwIP can run meanwhile.
//
// Rules: keep the locked section short, and do not call anything inside it that
// waits for the tcpip thread (sockets, netconn, netifapi, dns via api, logging
// that sends over the network). Calls from the tcpip thread itself are no-ops.

void HAL_TCPIP_Lock_Init(void);
void HAL_TCPIP_Lock(void);
void HAL_TCPIP_Unlock(void);

#endif
