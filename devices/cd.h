/** @file cd.h
 *
 *  @author Slinga
 *  @brief CD file system device: read-only .BUP saves from the CD's SATSAVES folder
 *  @bug No known bugs.
 */
#pragma once

#include "../libslinga/libslinga_conf.h"

#ifdef INCLUDE_CD

#include "../libslinga.h"

//
// The CD device lists the .BUP files in the SATSAVES folder of the CD
// (SAVES_DIRECTORY) as saves. It is read-only. Used by Save Game Copier to
// copy saves built into its own CD image to any writable device.
// Built on Jo Engine's jo_fs_* API (directory listing merged upstream in
// PR #120).
//

#define CD_BUP_HEADER_SIZE (64) ///< @brief Size in bytes of the .BUP header in front of each save's data

SLINGA_ERROR Cd_RegisterHandler(DEVICE_TYPE deviceType, PDEVICE_HANDLER* deviceHandler);

#endif
