/** @file modem_firmware.h
 *
 *  @author Slinga
 *  @brief NetLink firmware dump, a read-only device with one file
 *  @bug No known bugs.
 */
#pragma once

#include "../libslinga/libslinga_conf.h"

#ifdef INCLUDE_MODEM_FIRMWARE

#include "../libslinga.h"

//
// The modem firmware device lists exactly one file, the NetLink's 128 KB
// controller EPROM. Reading that file uploads a small program to the modem
// (with the firmware's AT** loader), which sends the ROM back. The device is
// read-only. Used by Save Game Copier to dump the firmware to any writable
// device. Shares its modem code with the modem device (modem.h).
//

#define MODEM_FIRMWARE_SIZE (128 * 1024) ///< @brief Size in bytes of the firmware file

SLINGA_ERROR ModemFirmware_RegisterHandler(DEVICE_TYPE deviceType, PDEVICE_HANDLER* deviceHandler);

#endif
