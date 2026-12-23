/** @file libslinga_conf.h
 *
 *  @author Slinga
 *  @brief libslinga internal configuration
 *  @bug No known bugs.
 */
#pragma once

// TODO: have all #defines here

//
// Include or exclude supported devices
//

#define INCLUDE_INTERNAL          1
#define INCLUDE_CARTRIDGE         1
#define INCLUDE_SERIAL            1 // stub for now
#define INCLUDE_RAM               1
#define INCLUDE_CD                1 // needs Jo Engine's jo_fs_* (directory listing)
#define INCLUDE_ACTION_REPLAY     1
#define INCLUDE_VCD_CARD_FIRMWARE 1
#define INCLUDE_MODEM_FIRMWARE    1 // needs Jo Engine's jo_modem_hw_* (modem.c)
#define INCLUDE_MODEM             1 // stub for now, needs Jo Engine's jo_modem_hw_* (modem.c)
//#define INCLUDE_SATIATIOR       1
//#define INCLUDE_MODE            1

//
// Include or exclude specific operations
//

// #define INCLUDE_READ
// #define INCLUDE_WRITE
// #define INCLUDE_STATE
// #define INCLUDE_LIST
// #define INCLUDE_DELETE
// #define INCLUDE_FORMAT
