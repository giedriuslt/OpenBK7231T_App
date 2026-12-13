#if PLATFORM_BL602 && !PLATFORM_BL_NEW

#include "../../new_common.h"
#include <FreeRTOS.h>
#include <task.h>
#include <semphr.h>
#include <string.h>
#include <lwip/opt.h>
#include <lwip/tcpip.h>
#include "hal_tcpip_lock_bl602.h"

#if !LWIP_TCPIP_CORE_LOCKING

// serialises our threads; recursive so a nested lock in the same thread is fine
static SemaphoreHandle_t g_lockMutex = 0;
// tcpip thread -> locker: "I am parked in the callback now"
static SemaphoreHandle_t g_parked = 0;
// locker -> tcpip thread: "you can continue"
static SemaphoreHandle_t g_release = 0;
// preallocated callback message, so locking never needs lwIP memory
static struct tcpip_callback_msg *g_parkMsg = 0;
static TaskHandle_t g_tcpipTask = 0;
// only touched while g_lockMutex is held
static int g_depth = 0;
static int g_isParked = 0;

// runs in the tcpip thread
static void HAL_TCPIP_Park(void *ctx) {
	(void)ctx;
	g_tcpipTask = xTaskGetCurrentTaskHandle();
	xSemaphoreGive(g_parked);
	xSemaphoreTake(g_release, portMAX_DELAY);
}

static int HAL_TCPIP_IsTcpipThread(void) {
	TaskHandle_t self = xTaskGetCurrentTaskHandle();
	if (g_tcpipTask) {
		return self == g_tcpipTask;
	}
	// not parked yet even once, so we don't have the handle; compare by name
	return strcmp(pcTaskGetName(self), TCPIP_THREAD_NAME) == 0;
}

// call once, before more than one thread can lock (MQTT_init does it)
void HAL_TCPIP_Lock_Init(void) {
	if (g_lockMutex) {
		return;
	}
	g_parked = xSemaphoreCreateBinary();
	g_release = xSemaphoreCreateBinary();
	g_lockMutex = xSemaphoreCreateRecursiveMutex();
}

void HAL_TCPIP_Lock(void) {
	// not initialised: behave like before (no-op)
	if (g_lockMutex == 0 || g_parked == 0 || g_release == 0) {
		return;
	}
	// the tcpip thread already has lwIP to itself
	if (HAL_TCPIP_IsTcpipThread()) {
		return;
	}
	xSemaphoreTakeRecursive(g_lockMutex, portMAX_DELAY);
	g_depth++;
	if (g_depth > 1) {
		// nested lock in the same thread, tcpip thread is already parked
		return;
	}
	if (g_parkMsg == 0) {
		g_parkMsg = tcpip_callbackmsg_new(HAL_TCPIP_Park, 0);
	}
	if (g_parkMsg == 0) {
		// out of lwIP memory: run unlocked like before rather than hang;
		// still serialised against our other threads by g_lockMutex
		g_isParked = 0;
		return;
	}
	// non-blocking post; the mailbox can be briefly full under heavy RX
	while (tcpip_callbackmsg_trycallback(g_parkMsg) != ERR_OK) {
		vTaskDelay(1);
	}
	xSemaphoreTake(g_parked, portMAX_DELAY);
	g_isParked = 1;
}

void HAL_TCPIP_Unlock(void) {
	if (g_lockMutex == 0 || g_parked == 0 || g_release == 0) {
		return;
	}
	if (HAL_TCPIP_IsTcpipThread()) {
		return;
	}
	g_depth--;
	if (g_depth == 0 && g_isParked) {
		g_isParked = 0;
		xSemaphoreGive(g_release);
	}
	xSemaphoreGiveRecursive(g_lockMutex);
}

#else

// real core locking is available, nothing to emulate
void HAL_TCPIP_Lock_Init(void) { }
void HAL_TCPIP_Lock(void) { LOCK_TCPIP_CORE(); }
void HAL_TCPIP_Unlock(void) { UNLOCK_TCPIP_CORE(); }

#endif // !LWIP_TCPIP_CORE_LOCKING

#endif // PLATFORM_BL602 && !PLATFORM_BL_NEW
