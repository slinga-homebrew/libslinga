/** @file vcd_card_firmware.c
 *
 *  @author Slinga, based on CyberWarriorX's work
 *  @brief VCD card firmware dump, a read-only device with one file
 *  @bug The start index and read size come from SGC 3.x and are not explained yet.
 */
#include "vcd_card_firmware.h"

#include <stdbool.h>

#ifdef INCLUDE_VCD_CARD_FIRMWARE

//
// Saturn BIOS functions for the VCD card
//

#define BIOS_IS_VCD_CARD_PRESENT    (0x06000274) ///< @brief Holds a pointer to the BIOS "is VCD card present" function
#define BIOS_GET_VCD_CARD_ROM       (0x06000298) ///< @brief Holds a pointer to the BIOS "read VCD card ROM" function

typedef int (*BIOS_IS_VCD_CARD_PRESENT_FN)(int index);
typedef int (*BIOS_GET_VCD_CARD_ROM_FN)(unsigned int index, unsigned int numIndexes, void* dest);

//
// Firmware layout
//

// TODO: what are these magic numbers? Taken from SGC 3.x (backends/vcd_card.c)
#define VCD_CARD_INDEX_SIZE         (0x800) ///< @brief Each BIOS index is 2048 bytes
#define VCD_CARD_FIRST_INDEX        (246)   ///< @brief First index of the firmware
#define VCD_CARD_INDEXES_PER_READ   (128)   ///< @brief Indexes read per BIOS call (256 KB)
#define VCD_CARD_NUM_READS          (VCD_CARD_FIRMWARE_SIZE / (VCD_CARD_INDEXES_PER_READ * VCD_CARD_INDEX_SIZE)) ///< @brief BIOS calls per dump

//
// The one file this device lists
//

#define VCD_CARD_FIRMWARE_FILENAME  "VCD_CARD.BUP"  ///< @brief Filename, same as SGC 3.x
#define VCD_CARD_FIRMWARE_SAVENAME  "VCD_CARD"      ///< @brief Save name, same as SGC 3.x
#define VCD_CARD_FIRMWARE_COMMENT   "FIRMWARE"      ///< @brief Save comment, same as SGC 3.x

//
// Device methods, only reached through the DEVICE_HANDLER table
//

static SLINGA_ERROR VcdCardFirmware_Init(DEVICE_TYPE deviceType);
static SLINGA_ERROR VcdCardFirmware_Fini(DEVICE_TYPE deviceType);
static SLINGA_ERROR VcdCardFirmware_GetDeviceName(DEVICE_TYPE deviceType, char** deviceName);
static SLINGA_ERROR VcdCardFirmware_IsPresent(DEVICE_TYPE deviceType);
static SLINGA_ERROR VcdCardFirmware_IsReadable(DEVICE_TYPE deviceType);
static SLINGA_ERROR VcdCardFirmware_IsWriteable(DEVICE_TYPE deviceType);
static SLINGA_ERROR VcdCardFirmware_Stat(DEVICE_TYPE deviceType, PBACKUP_STAT stat);
static SLINGA_ERROR VcdCardFirmware_List(DEVICE_TYPE deviceType, FLAGS flags, PSAVE_METADATA saves, unsigned int numSaves, unsigned int* savesFound);
static SLINGA_ERROR VcdCardFirmware_QueryFile(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, PSAVE_METADATA save);
static SLINGA_ERROR VcdCardFirmware_Read(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, unsigned char* buffer, unsigned int size, unsigned int* bytesRead);
static SLINGA_ERROR VcdCardFirmware_Write(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, const PSAVE_METADATA saveMetadata, const unsigned char* buffer, unsigned int size);
static SLINGA_ERROR VcdCardFirmware_Delete(DEVICE_TYPE deviceType, FLAGS flags, const char* filename);
static SLINGA_ERROR VcdCardFirmware_Format(DEVICE_TYPE deviceType);

//
// Helpers
//

static bool isFirmwareFilename(const char* filename);
static void copyString(char* dest, const char* src, unsigned int destSize);
static void fillMetadata(PSAVE_METADATA save);

DEVICE_HANDLER g_VcdCardFirmware_Handler = {0};

/**
 * @brief Registers the VCD card firmware device's methods
 *
 * @param[in] deviceType must be DEVICE_VCD_CARD_FIRMWARE
 * @param[out] deviceHandler set to the device's handler table on success
 *
 * @return SLINGA_SUCCESS on success
 */
SLINGA_ERROR VcdCardFirmware_RegisterHandler(DEVICE_TYPE deviceType, PDEVICE_HANDLER* deviceHandler)
{
    if(deviceType != DEVICE_VCD_CARD_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    if(!deviceHandler)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    g_VcdCardFirmware_Handler.init = VcdCardFirmware_Init;
    g_VcdCardFirmware_Handler.fini = VcdCardFirmware_Fini;
    g_VcdCardFirmware_Handler.get_device_name = VcdCardFirmware_GetDeviceName;
    g_VcdCardFirmware_Handler.is_present = VcdCardFirmware_IsPresent;
    g_VcdCardFirmware_Handler.is_readable = VcdCardFirmware_IsReadable;
    g_VcdCardFirmware_Handler.is_writeable = VcdCardFirmware_IsWriteable;
    g_VcdCardFirmware_Handler.stat = VcdCardFirmware_Stat;
    g_VcdCardFirmware_Handler.list = VcdCardFirmware_List;
    g_VcdCardFirmware_Handler.query_file = VcdCardFirmware_QueryFile;
    g_VcdCardFirmware_Handler.read = VcdCardFirmware_Read;
    g_VcdCardFirmware_Handler.write = VcdCardFirmware_Write;
    g_VcdCardFirmware_Handler.delete = VcdCardFirmware_Delete;
    g_VcdCardFirmware_Handler.format = VcdCardFirmware_Format;

    *deviceHandler = &g_VcdCardFirmware_Handler;

    return SLINGA_SUCCESS;
}

/**
 * @brief Initializes the device. Nothing to do
 *
 * @param[in] deviceType must be DEVICE_VCD_CARD_FIRMWARE
 *
 * @return SLINGA_SUCCESS on success
 */
static SLINGA_ERROR VcdCardFirmware_Init(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_VCD_CARD_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_SUCCESS;
}

/**
 * @brief Uninitializes the device. Nothing to do
 *
 * @param[in] deviceType must be DEVICE_VCD_CARD_FIRMWARE
 *
 * @return SLINGA_SUCCESS on success
 */
static SLINGA_ERROR VcdCardFirmware_Fini(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_VCD_CARD_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_SUCCESS;
}

/**
 * @brief Gets the device's name
 *
 * @param[in] deviceType must be DEVICE_VCD_CARD_FIRMWARE
 * @param[out] deviceName set to the device's name on success
 *
 * @return SLINGA_SUCCESS on success
 */
static SLINGA_ERROR VcdCardFirmware_GetDeviceName(DEVICE_TYPE deviceType, char** deviceName)
{
    if(deviceType != DEVICE_VCD_CARD_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    if(!deviceName)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    *deviceName = "VCD Card Firmware";

    return SLINGA_SUCCESS;
}

/**
 * @brief Checks whether a VCD card is inserted, through the Saturn BIOS
 *
 * @param[in] deviceType must be DEVICE_VCD_CARD_FIRMWARE
 *
 * @return SLINGA_SUCCESS if the VCD card is present, SLINGA_DEVICE_NOT_PRESENT if not
 */
static SLINGA_ERROR VcdCardFirmware_IsPresent(DEVICE_TYPE deviceType)
{
    BIOS_IS_VCD_CARD_PRESENT_FN biosIsVcdCardPresent = NULL;

    if(deviceType != DEVICE_VCD_CARD_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    if(g_Context.isPresent[deviceType])
    {
        // we already know device is present
        return SLINGA_SUCCESS;
    }

    // resolve the BIOS function
    biosIsVcdCardPresent = (BIOS_IS_VCD_CARD_PRESENT_FN)(*(volatile unsigned int*)BIOS_IS_VCD_CARD_PRESENT);
    if(!biosIsVcdCardPresent)
    {
        return SLINGA_DEVICE_NOT_PRESENT;
    }

    // the BIOS returns 0 when the card is present
    if(biosIsVcdCardPresent(0) != 0)
    {
        return SLINGA_DEVICE_NOT_PRESENT;
    }

    g_Context.isPresent[deviceType] = 1;
    return SLINGA_SUCCESS;
}

/**
 * @brief The firmware file can be read
 *
 * @param[in] deviceType must be DEVICE_VCD_CARD_FIRMWARE
 *
 * @return SLINGA_SUCCESS
 */
static SLINGA_ERROR VcdCardFirmware_IsReadable(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_VCD_CARD_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_SUCCESS;
}

/**
 * @brief The device is read-only
 *
 * @param[in] deviceType must be DEVICE_VCD_CARD_FIRMWARE
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR VcdCardFirmware_IsWriteable(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_VCD_CARD_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Reports the device as one full file with no free space
 *
 * @param[in] deviceType must be DEVICE_VCD_CARD_FIRMWARE
 * @param[out] stat filled out on success
 *
 * @return SLINGA_SUCCESS on success
 */
static SLINGA_ERROR VcdCardFirmware_Stat(DEVICE_TYPE deviceType, PBACKUP_STAT stat)
{
    if(deviceType != DEVICE_VCD_CARD_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    if(!stat)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    stat->total_bytes = VCD_CARD_FIRMWARE_SIZE;
    stat->block_size = VCD_CARD_INDEX_SIZE;
    stat->total_blocks = VCD_CARD_FIRMWARE_SIZE / VCD_CARD_INDEX_SIZE;
    stat->free_bytes = 0;
    stat->free_blocks = 0;
    stat->max_saves_possible = 1;

    return SLINGA_SUCCESS;
}

/**
 * @brief Lists the one firmware file
 *
 * @param[in] deviceType must be DEVICE_VCD_CARD_FIRMWARE
 * @param[in] flags unused
 * @param[out] saves the firmware file's metadata on success
 * @param[in] numSaves size in elements of saves, at least 1
 * @param[out] savesFound set to 1 on success
 *
 * @return SLINGA_SUCCESS on success
 */
static SLINGA_ERROR VcdCardFirmware_List(DEVICE_TYPE deviceType, FLAGS flags, PSAVE_METADATA saves, unsigned int numSaves, unsigned int* savesFound)
{
    UNUSED(flags);

    if(deviceType != DEVICE_VCD_CARD_FIRMWARE)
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
 * @param[in] deviceType must be DEVICE_VCD_CARD_FIRMWARE
 * @param[in] flags unused
 * @param[in] filename must be the firmware's filename
 * @param[out] save the firmware file's metadata on success
 *
 * @return SLINGA_SUCCESS on success, SLINGA_NOT_FOUND for any other filename
 */
static SLINGA_ERROR VcdCardFirmware_QueryFile(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, PSAVE_METADATA save)
{
    UNUSED(flags);

    if(deviceType != DEVICE_VCD_CARD_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    if(!filename || !save)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    if(!isFirmwareFilename(filename))
    {
        return SLINGA_NOT_FOUND;
    }

    fillMetadata(save);

    return SLINGA_SUCCESS;
}

/**
 * @brief Dumps the VCD card firmware through the Saturn BIOS
 *
 * @param[in] deviceType must be DEVICE_VCD_CARD_FIRMWARE
 * @param[in] flags unused
 * @param[in] filename must be the firmware's filename
 * @param[out] buffer the firmware on success
 * @param[in] size size in bytes of buffer, at least VCD_CARD_FIRMWARE_SIZE
 * @param[out] bytesRead set to VCD_CARD_FIRMWARE_SIZE on success
 *
 * @return SLINGA_SUCCESS on success
 */
static SLINGA_ERROR VcdCardFirmware_Read(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, unsigned char* buffer, unsigned int size, unsigned int* bytesRead)
{
    BIOS_GET_VCD_CARD_ROM_FN biosGetVcdCardRom = NULL;
    SLINGA_ERROR result = SLINGA_SUCCESS;
    unsigned int readSize = VCD_CARD_INDEXES_PER_READ * VCD_CARD_INDEX_SIZE;
    unsigned int i = 0;

    UNUSED(flags);

    if(deviceType != DEVICE_VCD_CARD_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    if(!filename || !buffer || !bytesRead)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    *bytesRead = 0;

    if(!isFirmwareFilename(filename))
    {
        return SLINGA_NOT_FOUND;
    }

    if(size < VCD_CARD_FIRMWARE_SIZE)
    {
        return SLINGA_BUFFER_TOO_SMALL;
    }

    result = VcdCardFirmware_IsPresent(deviceType);
    if(result != SLINGA_SUCCESS)
    {
        return result;
    }

    // resolve the BIOS function
    biosGetVcdCardRom = (BIOS_GET_VCD_CARD_ROM_FN)(*(volatile unsigned int*)BIOS_GET_VCD_CARD_ROM);
    if(!biosGetVcdCardRom)
    {
        return SLINGA_VCD_CARD_BIOS_FUNCTION_MISSING;
    }

    // read the firmware in 256 KB pieces, each into its own part of buffer
    for(i = 0; i < VCD_CARD_NUM_READS; i++)
    {
        if(biosGetVcdCardRom(VCD_CARD_FIRST_INDEX + (i * VCD_CARD_INDEXES_PER_READ),
                             VCD_CARD_INDEXES_PER_READ,
                             buffer + (i * readSize)) < 0)
        {
            return SLINGA_VCD_CARD_READ_FAILED;
        }
    }

    *bytesRead = VCD_CARD_FIRMWARE_SIZE;

    return SLINGA_SUCCESS;
}

/**
 * @brief The device is read-only
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR VcdCardFirmware_Write(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, const PSAVE_METADATA saveMetadata, const unsigned char* buffer, unsigned int size)
{
    UNUSED(flags);
    UNUSED(filename);
    UNUSED(saveMetadata);
    UNUSED(buffer);
    UNUSED(size);

    if(deviceType != DEVICE_VCD_CARD_FIRMWARE)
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
static SLINGA_ERROR VcdCardFirmware_Delete(DEVICE_TYPE deviceType, FLAGS flags, const char* filename)
{
    UNUSED(flags);
    UNUSED(filename);

    if(deviceType != DEVICE_VCD_CARD_FIRMWARE)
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
static SLINGA_ERROR VcdCardFirmware_Format(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_VCD_CARD_FIRMWARE)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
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
    const char* expected = VCD_CARD_FIRMWARE_FILENAME;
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
    copyString(save->filename, VCD_CARD_FIRMWARE_FILENAME, sizeof(save->filename));
    copyString(save->savename, VCD_CARD_FIRMWARE_SAVENAME, sizeof(save->savename));
    copyString(save->comment, VCD_CARD_FIRMWARE_COMMENT, sizeof(save->comment));
    save->language = LANGUAGE_JAPANESE;
    save->timestamp = 0;
    save->data_size = VCD_CARD_FIRMWARE_SIZE;
    save->block_size = 0;
}

#endif
