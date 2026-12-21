/** @file serial.h
 *
 *  @author Slinga
 *  @brief Serial port device
 *  @bug Stub: every method returns SLINGA_NOT_SUPPORTED for now.
 */
#pragma once

#include "../libslinga/libslinga_conf.h"

#ifdef INCLUDE_SERIAL

#include "../libslinga.h"

//
// The serial device transfers saves to and from the PC over the Saturn's
// serial port (with the PC program, server/sgc_server.py in Save Game Copier).
// A stub for now: every method returns SLINGA_NOT_SUPPORTED.
//

SLINGA_ERROR Serial_RegisterHandler(DEVICE_TYPE deviceType, PDEVICE_HANDLER* deviceHandler);

#endif
