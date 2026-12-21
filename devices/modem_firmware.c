/** @file modem_firmware.c
 *
 *  @author Slinga
 *  @brief NetLink firmware dump, a read-only device with one file
 *  @bug Only tested (as the Jo Engine demo) on a US NetLink. The Japanese Saturn modem's firmware is unknown.
 */
#include "modem_firmware.h"

#ifdef INCLUDE_MODEM_FIRMWARE

#include "modem.h"
#include "modem_firmware/netlink_dump_payload.h"

//
// The dump stream from the payload (modem_firmware/payload/payload.s):
// "NLDUMP1\n", the 16 x 8 KB ROM pages, then the 16-bit byte sum (low, high)
//

#define DUMP_HEADER             "NLDUMP1\n"                 ///< @brief Sent by the payload before the ROM
#define DUMP_HEADER_LEN         (sizeof(DUMP_HEADER) - 1)   ///< @brief Header length without the terminator
#define DUMP_SUM_LEN            2                           ///< @brief Bytes of the byte sum after the ROM
#define DUMP_HEADER_FRAMES      (3 * 60)                    ///< @brief Payload start to header: give up after 3 s
#define DUMP_IDLE_FRAMES        (5 * 60)                    ///< @brief No byte for 5 s once started: give up

//
// The one file this device lists
//

#define MODEM_FIRMWARE_FILENAME "NETLINK.BUP"   ///< @brief Filename, same pattern as the VCD card firmware
#define MODEM_FIRMWARE_SAVENAME "NETLINK"       ///< @brief Save name
#define MODEM_FIRMWARE_COMMENT  "FIRMWARE"      ///< @brief Save comment

//
// Device methods, only reached through the DEVICE_HANDLER table
//

static SLINGA_ERROR ModemFirmware_Init(DEVICE_TYPE deviceType);
static SLINGA_ERROR ModemFirmware_Fini(DEVICE_TYPE deviceType);
static SLINGA_ERROR ModemFirmware_GetDeviceName(DEVICE_TYPE deviceType, char** deviceName);
static SLINGA_ERROR ModemFirmware_IsPresent(DEVICE_TYPE deviceType);
static SLINGA_ERROR ModemFirmware_IsReadable(DEVICE_TYPE deviceType);
static SLINGA_ERROR ModemFirmware_IsWriteable(DEVICE_TYPE deviceType);
static SLINGA_ERROR ModemFirmware_Stat(DEVICE_TYPE deviceType, PBACKUP_STAT stat);
static SLINGA_ERROR ModemFirmware_List(DEVICE_TYPE deviceType, FLAGS flags, PSAVE_METADATA saves, unsigned int numSaves, unsigned int* savesFound);
static SLINGA_ERROR ModemFirmware_QueryFile(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, PSAVE_METADATA save);
static SLINGA_ERROR ModemFirmware_Read(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, unsigned char* buffer, unsigned int size, unsigned int* bytesRead);
static SLINGA_ERROR ModemFirmware_Write(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, const PSAVE_METADATA saveMetadata, const unsigned char* buffer, unsigned int size);
static SLINGA_ERROR ModemFirmware_Delete(DEVICE_TYPE deviceType, FLAGS flags, const char* filename);
static SLINGA_ERROR ModemFirmware_Format(DEVICE_TYPE deviceType);

//
// Helpers
//

static SLINGA_ERROR receiveImage(const jo_modem_hw_uart* uart, unsigned char* buffer, unsigned int* sentSum);
static bool isFirmwareFilename(const char* filename);
static void copyString(char* dest, const char* src, unsigned int destSize);
static void fillMetadata(PSAVE_METADATA save);

DEVICE_HANDLER g_ModemFirmware_Handler = {0};

/**
 * @brief Registers the modem firmware device's methods
 *
 * @param[in] deviceType must be DEVICE_MODEM_FIRMWARE
 * @param[out] deviceHandler set to the device's handler table on success
 *
 * @return SLINGA_SUCCESS on success
 */
SLINGA_ERROR ModemFirmware_RegisterHandler(DEVICE_TYPE deviceType, PDEVICE_HANDLER* deviceHandler)
{
    if(deviceType != DEVICE_MODEM_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    if(!deviceHandler)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    g_ModemFirmware_Handler.init = ModemFirmware_Init;
    g_ModemFirmware_Handler.fini = ModemFirmware_Fini;
    g_ModemFirmware_Handler.get_device_name = ModemFirmware_GetDeviceName;
    g_ModemFirmware_Handler.is_present = ModemFirmware_IsPresent;
    g_ModemFirmware_Handler.is_readable = ModemFirmware_IsReadable;
    g_ModemFirmware_Handler.is_writeable = ModemFirmware_IsWriteable;
    g_ModemFirmware_Handler.stat = ModemFirmware_Stat;
    g_ModemFirmware_Handler.list = ModemFirmware_List;
    g_ModemFirmware_Handler.query_file = ModemFirmware_QueryFile;
    g_ModemFirmware_Handler.read = ModemFirmware_Read;
    g_ModemFirmware_Handler.write = ModemFirmware_Write;
    g_ModemFirmware_Handler.delete = ModemFirmware_Delete;
    g_ModemFirmware_Handler.format = ModemFirmware_Format;

    *deviceHandler = &g_ModemFirmware_Handler;

    return SLINGA_SUCCESS;
}

/**
 * @brief Initializes the device. Nothing to do
 *
 * @param[in] deviceType must be DEVICE_MODEM_FIRMWARE
 *
 * @return SLINGA_SUCCESS on success
 */
static SLINGA_ERROR ModemFirmware_Init(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_MODEM_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_SUCCESS;
}

/**
 * @brief Uninitializes the device. Nothing to do
 *
 * @param[in] deviceType must be DEVICE_MODEM_FIRMWARE
 *
 * @return SLINGA_SUCCESS on success
 */
static SLINGA_ERROR ModemFirmware_Fini(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_MODEM_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_SUCCESS;
}

/**
 * @brief Gets the device's name
 *
 * @param[in] deviceType must be DEVICE_MODEM_FIRMWARE
 * @param[out] deviceName set to the device's name on success
 *
 * @return SLINGA_SUCCESS on success
 */
static SLINGA_ERROR ModemFirmware_GetDeviceName(DEVICE_TYPE deviceType, char** deviceName)
{
    if(deviceType != DEVICE_MODEM_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    if(!deviceName)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    *deviceName = "NetLink Firmware";

    return SLINGA_SUCCESS;
}

/**
 * @brief Checks whether a NetLink or Saturn modem is connected
 *
 * @remarks The first check of any modem device powers the modem on (blocks ~0.7 s, see modemIsPresent()).
 *
 * @param[in] deviceType must be DEVICE_MODEM_FIRMWARE
 *
 * @return SLINGA_SUCCESS if the modem is present, SLINGA_DEVICE_NOT_PRESENT if not
 */
static SLINGA_ERROR ModemFirmware_IsPresent(DEVICE_TYPE deviceType)
{
    SLINGA_ERROR result = SLINGA_SUCCESS;

    if(deviceType != DEVICE_MODEM_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    if(g_Context.isPresent[deviceType])
    {
        // we already know device is present
        return SLINGA_SUCCESS;
    }

    result = modemIsPresent();
    if(result != SLINGA_SUCCESS)
    {
        return result;
    }

    g_Context.isPresent[deviceType] = true;
    return SLINGA_SUCCESS;
}

/**
 * @brief The firmware file can be read
 *
 * @param[in] deviceType must be DEVICE_MODEM_FIRMWARE
 *
 * @return SLINGA_SUCCESS
 */
static SLINGA_ERROR ModemFirmware_IsReadable(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_MODEM_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_SUCCESS;
}

/**
 * @brief The device is read-only
 *
 * @param[in] deviceType must be DEVICE_MODEM_FIRMWARE
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR ModemFirmware_IsWriteable(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_MODEM_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Reports the device as one full file with no free space
 *
 * @param[in] deviceType must be DEVICE_MODEM_FIRMWARE
 * @param[out] stat filled out on success
 *
 * @return SLINGA_SUCCESS on success
 */
static SLINGA_ERROR ModemFirmware_Stat(DEVICE_TYPE deviceType, PBACKUP_STAT stat)
{
    if(deviceType != DEVICE_MODEM_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    if(!stat)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    stat->total_bytes = MODEM_FIRMWARE_SIZE;
    stat->block_size = ROM_PAGE_SIZE;
    stat->total_blocks = ROM_PAGES;
    stat->free_bytes = 0;
    stat->free_blocks = 0;
    stat->max_saves_possible = 1;

    return SLINGA_SUCCESS;
}

/**
 * @brief Lists the one firmware file
 *
 * @param[in] deviceType must be DEVICE_MODEM_FIRMWARE
 * @param[in] flags unused
 * @param[out] saves the firmware file's metadata on success
 * @param[in] numSaves size in elements of saves, at least 1
 * @param[out] savesFound set to 1 on success
 *
 * @return SLINGA_SUCCESS on success
 */
static SLINGA_ERROR ModemFirmware_List(DEVICE_TYPE deviceType, FLAGS flags, PSAVE_METADATA saves, unsigned int numSaves, unsigned int* savesFound)
{
    UNUSED(flags);

    if(deviceType != DEVICE_MODEM_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    if(!saves || !savesFound)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    if(numSaves < 1)
    {
        return SLINGA_BUFFER_TOO_SMALL;
    }

    fillMetadata(&saves[0]);
    *savesFound = 1;

    return SLINGA_SUCCESS;
}

/**
 * @brief Gets the firmware file's metadata
 *
 * @param[in] deviceType must be DEVICE_MODEM_FIRMWARE
 * @param[in] flags unused
 * @param[in] filename must be the firmware's filename
 * @param[out] save the firmware file's metadata on success
 *
 * @return SLINGA_SUCCESS on success, SLINGA_NOT_FOUND for any other filename
 */
static SLINGA_ERROR ModemFirmware_QueryFile(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, PSAVE_METADATA save)
{
    bool isFirmware = false;

    UNUSED(flags);

    if(deviceType != DEVICE_MODEM_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    if(!filename || !save)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    isFirmware = isFirmwareFilename(filename);
    if(!isFirmware)
    {
        return SLINGA_NOT_FOUND;
    }

    fillMetadata(save);

    return SLINGA_SUCCESS;
}

/**
 * @brief Dumps the NetLink's firmware
 *
 * @remarks Blocking: a few seconds of setup, then about 11 s at 115200 (US NetLink) or 91 s at 14400
 *          (any other modem). The modem's firmware restarts afterwards: any modem device must set it
 *          up again (modemSetup() does).
 *
 * @param[in] deviceType must be DEVICE_MODEM_FIRMWARE
 * @param[in] flags unused
 * @param[in] filename must be the firmware's filename
 * @param[out] buffer the firmware on success
 * @param[in] size size in bytes of buffer, at least MODEM_FIRMWARE_SIZE
 * @param[out] bytesRead set to MODEM_FIRMWARE_SIZE on success
 *
 * @return SLINGA_SUCCESS on success
 */
static SLINGA_ERROR ModemFirmware_Read(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, unsigned char* buffer, unsigned int size, unsigned int* bytesRead)
{
    SLINGA_ERROR result = SLINGA_SUCCESS;
    jo_modem_hw_result modemResult = JO_MODEM_HW_ERROR;
    const jo_modem_hw_uart* uart = NULL;
    bool isFirmware = false;
    bool isNetLink = false;
    unsigned int sentSum = 0;
    unsigned int sum = 0;
    unsigned int i = 0;

    UNUSED(flags);

    if(deviceType != DEVICE_MODEM_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    if(!filename || !buffer || !bytesRead)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    *bytesRead = 0;

    isFirmware = isFirmwareFilename(filename);
    if(!isFirmware)
    {
        return SLINGA_NOT_FOUND;
    }

    if(size < MODEM_FIRMWARE_SIZE)
    {
        return SLINGA_BUFFER_TOO_SMALL;
    }

    // AT at 14400 works with both modems
    result = modemSetup(MODEM_DIVISOR_DEFAULT);
    if(result != SLINGA_SUCCESS)
    {
        return result;
    }

    // 115200 is proven on the US NetLink only; the Japanese modem's UART stops at 14400
    result = modemIsNetLink(&isNetLink);
    if(result != SLINGA_SUCCESS)
    {
        return result;
    }

    if(isNetLink)
    {
        result = modemSetup(MODEM_DIVISOR_FAST);
        if(result != SLINGA_SUCCESS)
        {
            return result;
        }
    }

    result = modemGetUart(&uart);
    if(result != SLINGA_SUCCESS)
    {
        return result;
    }

    // upload and start the payload; from here on the modem's settings are gone
    modemResult = jo_modem_hw_run_program(uart, g_payload_srec, (int)PAYLOAD_SREC_COUNT);
    modemFirmwareRestarted();
    if(modemResult != JO_MODEM_HW_OK)
    {
        return SLINGA_MODEM_PROGRAM_FAILED;
    }

    result = receiveImage(uart, buffer, &sentSum);

    // the payload restarts the firmware once the Saturn has read everything
    modemFirmwareRestarted();

    if(result != SLINGA_SUCCESS)
    {
        return result;
    }

    // the payload sends its own byte sum: tells a bad transfer from a different ROM
    for(i = 0; i < MODEM_FIRMWARE_SIZE; i++)
    {
        sum += buffer[i];
    }

    sum &= 0xFFFF;
    if(sum != sentSum)
    {
        return SLINGA_MODEM_FIRMWARE_CHECKSUM_MISMATCH;
    }

    *bytesRead = MODEM_FIRMWARE_SIZE;

    return SLINGA_SUCCESS;
}

/**
 * @brief The device is read-only
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR ModemFirmware_Write(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, const PSAVE_METADATA saveMetadata, const unsigned char* buffer, unsigned int size)
{
    UNUSED(flags);
    UNUSED(filename);
    UNUSED(saveMetadata);
    UNUSED(buffer);
    UNUSED(size);

    if(deviceType != DEVICE_MODEM_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief The device is read-only
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR ModemFirmware_Delete(DEVICE_TYPE deviceType, FLAGS flags, const char* filename)
{
    UNUSED(flags);
    UNUSED(filename);

    if(deviceType != DEVICE_MODEM_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief The device is read-only
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR ModemFirmware_Format(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_MODEM_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Receives the payload's stream: skips to the header, then the ROM and the byte sum
 *
 * @remarks Polls the UART directly. The payload waits whenever the Saturn's RX FIFO is full,
 *          so no byte is dropped however slowly this reads.
 *
 * @param[in] uart the modem's UART
 * @param[out] buffer the ROM, MODEM_FIRMWARE_SIZE bytes
 * @param[out] sentSum the payload's 16-bit byte sum
 *
 * @return SLINGA_SUCCESS on success, SLINGA_MODEM_TIMEOUT if the payload didn't start or stalled
 */
static SLINGA_ERROR receiveImage(const jo_modem_hw_uart* uart, unsigned char* buffer, unsigned int* sentSum)
{
    unsigned char sumBytes[DUMP_SUM_LEN] = {0};
    unsigned int headerPos = 0;
    unsigned int received = 0;
    unsigned int sumReceived = 0;
    unsigned int start = jo_core_get_vblank_count();
    unsigned int lastByte = start;
    unsigned int now = start;
    unsigned char lsr = 0;
    unsigned char c = 0;

    while(sumReceived < DUMP_SUM_LEN)
    {
        now = jo_core_get_vblank_count();

        if(headerPos < DUMP_HEADER_LEN && now - start > DUMP_HEADER_FRAMES)
        {
            // the payload didn't start
            return SLINGA_MODEM_TIMEOUT;
        }

        if(headerPos >= DUMP_HEADER_LEN && now - lastByte > DUMP_IDLE_FRAMES)
        {
            // the transfer stalled
            return SLINGA_MODEM_TIMEOUT;
        }

        lsr = jo_modem_hw_reg_read(uart, JO_MODEM_HW_LSR);
        if(!(lsr & JO_MODEM_HW_LSR_DR))
        {
            continue;
        }

        c = jo_modem_hw_reg_read(uart, JO_MODEM_HW_RBR);
        lastByte = now;

        if(headerPos < DUMP_HEADER_LEN)
        {
            // skip anything before the header
            if(c == (unsigned char)DUMP_HEADER[headerPos])
            {
                headerPos++;
            }
            else if(c == (unsigned char)DUMP_HEADER[0])
            {
                headerPos = 1;
            }
            else
            {
                headerPos = 0;
            }
        }
        else if(received < MODEM_FIRMWARE_SIZE)
        {
            buffer[received] = c;
            received++;
        }
        else
        {
            sumBytes[sumReceived] = c;
            sumReceived++;
        }
    }

    *sentSum = sumBytes[0] | (sumBytes[1] << 8);

    return SLINGA_SUCCESS;
}

/**
 * @brief Checks whether filename is the firmware's filename (exact match)
 *
 * @param[in] filename filename to check
 *
 * @return true if it matches, false if not
 */
static bool isFirmwareFilename(const char* filename)
{
    const char* expected = MODEM_FIRMWARE_FILENAME;
    unsigned int i = 0;

    for(i = 0; expected[i]; i++)
    {
        if(filename[i] != expected[i])
        {
            return false;
        }
    }

    // filename must end where expected ends
    return filename[i] == '\0';
}

/**
 * @brief Copies a string, truncating it to fit, always NULL terminated
 *
 * @param[out] dest destination buffer
 * @param[in] src string to copy
 * @param[in] destSize size in bytes of dest, at least 1
 */
static void copyString(char* dest, const char* src, unsigned int destSize)
{
    unsigned int i = 0;

    for(i = 0; i + 1 < destSize && src[i]; i++)
    {
        dest[i] = src[i];
    }

    dest[i] = '\0';
}

/**
 * @brief Fills out the firmware file's metadata
 *
 * @param[out] save metadata to fill out
 */
static void fillMetadata(PSAVE_METADATA save)
{
    copyString(save->filename, MODEM_FIRMWARE_FILENAME, sizeof(save->filename));
    copyString(save->savename, MODEM_FIRMWARE_SAVENAME, sizeof(save->savename));
    copyString(save->comment, MODEM_FIRMWARE_COMMENT, sizeof(save->comment));
    save->language = LANGUAGE_JAPANESE;
    save->timestamp = 0;
    save->data_size = MODEM_FIRMWARE_SIZE;
    save->block_size = 0;
}

#endif
