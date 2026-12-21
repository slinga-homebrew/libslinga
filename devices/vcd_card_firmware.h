/** @file vcd_card_firmware.h
 *
 *  @author Slinga
 *  @brief VCD card firmware dump, a read-only device with one file
 *  @bug No known bugs.
 */
#pragma once

#include "../libslinga/libslinga_conf.h"

#ifdef INCLUDE_VCD_CARD_FIRMWARE

#include "../libslinga.h"

//
// The VCD card firmware device lists exactly one file, the VCD card's
// firmware. Reading that file dumps the firmware through the Saturn BIOS.
// The device is read-only. Used by Save Game Copier to dump the firmware to
// any writable device.
//

#define VCD_CARD_FIRMWARE_SIZE (512 * 1024) ///< @brief Size in bytes of the firmware file

SLINGA_ERROR VcdCardFirmware_RegisterHandler(DEVICE_TYPE deviceType, PDEVICE_HANDLER* deviceHandler);

#endif
