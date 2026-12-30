/** @file modem.c
 *
 *  @author Slinga
 *  @brief NetLink / Saturn modem functions shared by the modem devices
 *  @bug Only tested through the firmware dump demo on a US NetLink.
 */
#include "modem.h"
#include "../libslinga/saturn.h" // get_cartridge_type()

#if defined(INCLUDE_MODEM) || defined(INCLUDE_MODEM_FIRMWARE)

#define MODEM_SETTLE_FRAMES     (3 * 60)    ///< @brief On hardware an AT probe right after power-on or a restart gets no OK
#define MODEM_PROBE_ATTEMPTS    3           ///< @brief AT probes before giving up
#define MODEM_RATE_FRAMES       6           ///< @brief Wait after changing the divisor
#define MODEM_NETLINK_IDENT     "SEGA NetLink Adapter" ///< @brief Start of the US NetLink's ATI4 reply

/** @brief State of the modem, shared by the modem devices */
typedef struct _MODEM_STATE
{
    bool isChecked;             ///< @brief true once the modem was powered on and looked for
    bool isPresent;             ///< @brief true if the modem was found
    bool isSetUp;               ///< @brief true while the firmware answers AT with echo off
    unsigned short divisor;     ///< @brief Rate the modem was set up at
    unsigned int readyFrame;    ///< @brief VBLANK count from which the firmware is expected to answer AT
    jo_modem_hw_uart uart;      ///< @brief The modem's UART, valid when isPresent
} MODEM_STATE, *PMODEM_STATE;

static MODEM_STATE g_ModemState = {0};

#ifdef INCLUDE_MODEM

//
// Modem device: a stub, every method returns SLINGA_NOT_SUPPORTED for now
//

static SLINGA_ERROR Modem_Init(DEVICE_TYPE deviceType);
static SLINGA_ERROR Modem_Fini(DEVICE_TYPE deviceType);
static SLINGA_ERROR Modem_GetDeviceName(DEVICE_TYPE deviceType, char** deviceName);
static SLINGA_ERROR Modem_IsPresent(DEVICE_TYPE deviceType);
static SLINGA_ERROR Modem_IsReadable(DEVICE_TYPE deviceType);
static SLINGA_ERROR Modem_IsWriteable(DEVICE_TYPE deviceType);
static SLINGA_ERROR Modem_Stat(DEVICE_TYPE deviceType, PBACKUP_STAT stat);
static SLINGA_ERROR Modem_List(DEVICE_TYPE deviceType, FLAGS flags, PSAVE_METADATA saves, unsigned int numSaves, unsigned int* savesFound);
static SLINGA_ERROR Modem_QueryFile(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, PSAVE_METADATA save);
static SLINGA_ERROR Modem_Read(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, unsigned char* buffer, unsigned int size, unsigned int* bytesRead);
static SLINGA_ERROR Modem_Write(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, const PSAVE_METADATA saveMetadata, const unsigned char* buffer, unsigned int size);
static SLINGA_ERROR Modem_Delete(DEVICE_TYPE deviceType, FLAGS flags, const char* filename);
static SLINGA_ERROR Modem_Format(DEVICE_TYPE deviceType);

DEVICE_HANDLER g_Modem_Handler = {0};

/**
 * @brief Registers the modem device's methods
 *
 * @param[in] deviceType must be DEVICE_MODEM
 * @param[out] deviceHandler set to the device's handler table on success
 *
 * @return SLINGA_SUCCESS on success
 */
SLINGA_ERROR Modem_RegisterHandler(DEVICE_TYPE deviceType, PDEVICE_HANDLER* deviceHandler)
{
    if(deviceType != DEVICE_MODEM)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    if(!deviceHandler)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    g_Modem_Handler.init = Modem_Init;
    g_Modem_Handler.fini = Modem_Fini;
    g_Modem_Handler.get_device_name = Modem_GetDeviceName;
    g_Modem_Handler.is_present = Modem_IsPresent;
    g_Modem_Handler.is_readable = Modem_IsReadable;
    g_Modem_Handler.is_writeable = Modem_IsWriteable;
    g_Modem_Handler.stat = Modem_Stat;
    g_Modem_Handler.list = Modem_List;
    g_Modem_Handler.query_file = Modem_QueryFile;
    g_Modem_Handler.read = Modem_Read;
    g_Modem_Handler.write = Modem_Write;
    g_Modem_Handler.delete = Modem_Delete;
    g_Modem_Handler.format = Modem_Format;

    *deviceHandler = &g_Modem_Handler;

    return SLINGA_SUCCESS;
}

/**
 * @brief Initializes the device. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_MODEM
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Modem_Init(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_MODEM)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Uninitializes the device. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_MODEM
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Modem_Fini(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_MODEM)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Gets the device's name. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_MODEM
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Modem_GetDeviceName(DEVICE_TYPE deviceType, char** deviceName)
{
    UNUSED(deviceName);

    if(deviceType != DEVICE_MODEM)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Checks whether the modem is present. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_MODEM
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Modem_IsPresent(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_MODEM)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Checks whether saves can be read from the modem. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_MODEM
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Modem_IsReadable(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_MODEM)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Checks whether saves can be written to the modem. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_MODEM
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Modem_IsWriteable(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_MODEM)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Gets the free and used space. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_MODEM
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Modem_Stat(DEVICE_TYPE deviceType, PBACKUP_STAT stat)
{
    UNUSED(stat);

    if(deviceType != DEVICE_MODEM)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Lists the saves. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_MODEM
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Modem_List(DEVICE_TYPE deviceType, FLAGS flags, PSAVE_METADATA saves, unsigned int numSaves, unsigned int* savesFound)
{
    UNUSED(flags);
    UNUSED(saves);
    UNUSED(numSaves);
    UNUSED(savesFound);

    if(deviceType != DEVICE_MODEM)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Gets a save's metadata. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_MODEM
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Modem_QueryFile(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, PSAVE_METADATA save)
{
    UNUSED(flags);
    UNUSED(filename);
    UNUSED(save);

    if(deviceType != DEVICE_MODEM)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Reads a save. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_MODEM
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Modem_Read(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, unsigned char* buffer, unsigned int size, unsigned int* bytesRead)
{
    UNUSED(flags);
    UNUSED(filename);
    UNUSED(buffer);
    UNUSED(size);
    UNUSED(bytesRead);

    if(deviceType != DEVICE_MODEM)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Writes a save. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_MODEM
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Modem_Write(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, const PSAVE_METADATA saveMetadata, const unsigned char* buffer, unsigned int size)
{
    UNUSED(flags);
    UNUSED(filename);
    UNUSED(saveMetadata);
    UNUSED(buffer);
    UNUSED(size);

    if(deviceType != DEVICE_MODEM)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Deletes a save. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_MODEM
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Modem_Delete(DEVICE_TYPE deviceType, FLAGS flags, const char* filename)
{
    UNUSED(flags);
    UNUSED(filename);

    if(deviceType != DEVICE_MODEM)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Formats the device. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_MODEM
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Modem_Format(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_MODEM)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

#endif

//
// Shared modem functions, used by every modem device
//

static bool startsWith(const char* text, const char* prefix);
static void waitUntilReady(void);

/**
 * @brief Powers the modem on and looks for its UART, once
 *
 * @remarks The first call blocks about 0.7 s and restarts the modem (dropping any call).
 *          Later calls return the cached result.
 * @remarks The modem sits in the cartridge slot, so when the slot holds a known backup or
 *          RAM cartridge it isn't probed at all. The probe writes to the modem's scratch
 *          register, and the second address it tries (0x04895001) is in the cartridge's CS1
 *          area: on a backup cartridge that mirrors its memory there (Yabause does), the
 *          probe passes and writes into the save data.
 *
 * @return SLINGA_SUCCESS if the modem is present, SLINGA_DEVICE_NOT_PRESENT if not
 */
SLINGA_ERROR modemIsPresent(void)
{
    SATURN_CARTRIDGE_TYPE cartType = CARTRIDGE_NONE;
    SLINGA_ERROR result = SLINGA_SUCCESS;
    bool found = false;
    unsigned int now = 0;

    if(g_ModemState.isChecked)
    {
        if(g_ModemState.isPresent)
        {
            return SLINGA_SUCCESS;
        }

        return SLINGA_DEVICE_NOT_PRESENT;
    }

    // a known backup or RAM cartridge is in the slot, so the modem can't be there
    result = get_cartridge_type(&cartType);
    if(result == SLINGA_SUCCESS)
    {
        g_ModemState.isChecked = true;
        g_ModemState.isPresent = false;
        return SLINGA_DEVICE_NOT_PRESENT;
    }

    // power on (blocks ~0.7 s), then look for the UART at its two addresses
    jo_modem_hw_power_on();
    found = jo_modem_hw_detect(&g_ModemState.uart);
    now = jo_core_get_vblank_count();

    g_ModemState.isChecked = true;
    g_ModemState.isPresent = found;
    g_ModemState.isSetUp = false;
    g_ModemState.readyFrame = now + MODEM_SETTLE_FRAMES;

    if(!found)
    {
        return SLINGA_DEVICE_NOT_PRESENT;
    }

    return SLINGA_SUCCESS;
}

/**
 * @brief Gets the firmware to answer AT at 14400 with echo off, then switches to the given rate
 *
 * @remarks Blocking (a few seconds the first time: waits until the firmware is ready).
 *          Does nothing if the modem is already set up at that rate.
 *
 * @param[in] divisor JO_MODEM_HW_DIVISOR_*; MODEM_DIVISOR_DEFAULT works with both modems
 *
 * @return SLINGA_SUCCESS on success
 */
SLINGA_ERROR modemSetup(unsigned short divisor)
{
    SLINGA_ERROR result = SLINGA_SUCCESS;
    jo_modem_hw_result modemResult = JO_MODEM_HW_TIMEOUT_ERROR;
    unsigned int attempt = 0;

    if(!divisor)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    result = modemIsPresent();
    if(result != SLINGA_SUCCESS)
    {
        return result;
    }

    if(g_ModemState.isSetUp && g_ModemState.divisor == divisor)
    {
        // already set up at this rate
        return SLINGA_SUCCESS;
    }

    g_ModemState.isSetUp = false;
    waitUntilReady();

    // AT at 14400 works with both the NetLink and the Japanese modem
    for(attempt = 0; attempt < MODEM_PROBE_ATTEMPTS; attempt++)
    {
        modemResult = jo_modem_hw_probe(&g_ModemState.uart, MODEM_DIVISOR_DEFAULT);
        if(modemResult == JO_MODEM_HW_OK)
        {
            break;
        }
    }

    if(modemResult != JO_MODEM_HW_OK)
    {
        return SLINGA_MODEM_NO_ANSWER;
    }

    // echo off
    modemResult = jo_modem_hw_command(&g_ModemState.uart, "ATE0", JO_MODEM_HW_TIMEOUT);
    if(modemResult != JO_MODEM_HW_OK)
    {
        return SLINGA_MODEM_COMMAND_FAILED;
    }

    if(divisor != MODEM_DIVISOR_DEFAULT)
    {
        // the firmware follows the divisor the Saturn writes
        jo_modem_hw_set_divisor(&g_ModemState.uart, divisor);
        modemWaitFrames(MODEM_RATE_FRAMES);
        jo_modem_hw_flush_rx(&g_ModemState.uart);

        modemResult = jo_modem_hw_command(&g_ModemState.uart, "AT", JO_MODEM_HW_TIMEOUT);
        if(modemResult != JO_MODEM_HW_OK)
        {
            return SLINGA_MODEM_NO_ANSWER;
        }
    }

    g_ModemState.isSetUp = true;
    g_ModemState.divisor = divisor;

    return SLINGA_SUCCESS;
}

/**
 * @brief Checks whether the modem is a US NetLink (ATI4 starts with "SEGA NetLink Adapter")
 *
 * @remarks The modem must be set up (modemSetup()).
 *
 * @param[out] isNetLink true for a US NetLink, false for any other firmware (e.g. the Japanese modem)
 *
 * @return SLINGA_SUCCESS on success
 */
SLINGA_ERROR modemIsNetLink(bool* isNetLink)
{
    jo_modem_hw_result modemResult = JO_MODEM_HW_TIMEOUT_ERROR;
    const char* response = NULL;
    bool isEcho = false;

    if(!isNetLink)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    *isNetLink = false;

    if(!g_ModemState.isSetUp)
    {
        return SLINGA_MODEM_NOT_SET_UP;
    }

    modemResult = jo_modem_hw_command(&g_ModemState.uart, "ATI4", JO_MODEM_HW_TIMEOUT);
    if(modemResult != JO_MODEM_HW_OK)
    {
        return SLINGA_MODEM_COMMAND_FAILED;
    }

    response = jo_modem_hw_get_response();
    if(!response)
    {
        return SLINGA_MODEM_COMMAND_FAILED;
    }

    // skip the command's echo line, if echo was still on
    isEcho = startsWith(response, "ATI4");
    if(isEcho)
    {
        while(*response && *response != '\n')
        {
            response++;
        }

        if(*response == '\n')
        {
            response++;
        }
    }

    *isNetLink = startsWith(response, MODEM_NETLINK_IDENT);

    return SLINGA_SUCCESS;
}

/**
 * @brief Gets the modem's UART, for talking to it directly
 *
 * @param[out] uart the modem's UART on success
 *
 * @return SLINGA_SUCCESS on success, SLINGA_DEVICE_NOT_PRESENT if the modem wasn't found
 */
SLINGA_ERROR modemGetUart(const jo_modem_hw_uart** uart)
{
    SLINGA_ERROR result = SLINGA_SUCCESS;

    if(!uart)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    result = modemIsPresent();
    if(result != SLINGA_SUCCESS)
    {
        return result;
    }

    *uart = &g_ModemState.uart;

    return SLINGA_SUCCESS;
}

/**
 * @brief Records that the modem's firmware restarted (e.g. after a program run with AT**)
 *
 * @remarks Every setting is gone (rate, echo, S-registers): the next modemSetup() starts over,
 *          after waiting for the firmware to boot.
 */
void modemFirmwareRestarted(void)
{
    unsigned int now = jo_core_get_vblank_count();

    g_ModemState.isSetUp = false;
    g_ModemState.readyFrame = now + MODEM_SETTLE_FRAMES;
}

/**
 * @brief Waits the given number of frames (VBLANKs)
 *
 * @param[in] frames frames to wait
 */
void modemWaitFrames(unsigned int frames)
{
    unsigned int start = jo_core_get_vblank_count();
    unsigned int now = start;

    while(now - start < frames)
    {
        now = jo_core_get_vblank_count();
    }
}

/**
 * @brief Waits until the firmware is expected to answer AT after power-on or a restart
 */
static void waitUntilReady(void)
{
    unsigned int now = jo_core_get_vblank_count();

    // signed difference, so the VBLANK counter wrapping around is fine
    while((int)(g_ModemState.readyFrame - now) > 0)
    {
        now = jo_core_get_vblank_count();
    }
}

/**
 * @brief Checks whether text starts with prefix
 *
 * @param[in] text text to check
 * @param[in] prefix expected start
 *
 * @return true if text starts with prefix
 */
static bool startsWith(const char* text, const char* prefix)
{
    unsigned int i = 0;

    for(i = 0; prefix[i]; i++)
    {
        if(text[i] != prefix[i])
        {
            return false;
        }
    }

    return true;
}

#endif
