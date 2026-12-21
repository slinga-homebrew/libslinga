/** @file modem.h
 *
 *  @author Slinga
 *  @brief NetLink / Saturn modem functions shared by the modem devices
 *  @bug No known bugs.
 */
#pragma once

#include "../libslinga/libslinga_conf.h"

#if defined(INCLUDE_MODEM) || defined(INCLUDE_MODEM_FIRMWARE)

#include "../libslinga.h"

#include <stdbool.h>
#include <jo/jo.h>
#include <jo/modem_hw.h>

//
// The modem device (save transfers over the NetLink, a stub for now: every
// method returns SLINGA_NOT_SUPPORTED) and the functions shared by every
// device that talks to the NetLink: the modem device and the modem_firmware
// device (firmware dump).
// Built on Jo Engine's jo_modem_hw_* API. The modem is powered on and
// detected once; the result is kept here so a second device doesn't
// power-cycle it again.
//

#define MODEM_DIVISOR_DEFAULT   JO_MODEM_HW_DIVISOR_14400   ///< @brief Rate that works with both the NetLink and the Japanese Saturn modem
#define MODEM_DIVISOR_FAST      JO_MODEM_HW_DIVISOR_115200  ///< @brief Fastest rate, proven on the US NetLink only

#ifdef INCLUDE_MODEM
SLINGA_ERROR Modem_RegisterHandler(DEVICE_TYPE deviceType, PDEVICE_HANDLER* deviceHandler);
#endif

SLINGA_ERROR modemIsPresent(void);
SLINGA_ERROR modemSetup(unsigned short divisor);
SLINGA_ERROR modemIsNetLink(bool* isNetLink);
SLINGA_ERROR modemGetUart(const jo_modem_hw_uart** uart);
void modemFirmwareRestarted(void);
void modemWaitFrames(unsigned int frames);

#endif
