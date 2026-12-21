/** @file serial.c
 *
 *  @author Slinga
 *  @brief Serial port device
 *  @bug Stub: every method returns SLINGA_NOT_SUPPORTED for now.
 */
#include "serial.h"

#ifdef INCLUDE_SERIAL

//
// Device methods, only reached through the DEVICE_HANDLER table
//

static SLINGA_ERROR Serial_Init(DEVICE_TYPE deviceType);
static SLINGA_ERROR Serial_Fini(DEVICE_TYPE deviceType);
static SLINGA_ERROR Serial_GetDeviceName(DEVICE_TYPE deviceType, char** deviceName);
static SLINGA_ERROR Serial_IsPresent(DEVICE_TYPE deviceType);
static SLINGA_ERROR Serial_IsReadable(DEVICE_TYPE deviceType);
static SLINGA_ERROR Serial_IsWriteable(DEVICE_TYPE deviceType);
static SLINGA_ERROR Serial_Stat(DEVICE_TYPE deviceType, PBACKUP_STAT stat);
static SLINGA_ERROR Serial_List(DEVICE_TYPE deviceType, FLAGS flags, PSAVE_METADATA saves, unsigned int numSaves, unsigned int* savesFound);
static SLINGA_ERROR Serial_QueryFile(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, PSAVE_METADATA save);
static SLINGA_ERROR Serial_Read(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, unsigned char* buffer, unsigned int size, unsigned int* bytesRead);
static SLINGA_ERROR Serial_Write(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, const PSAVE_METADATA saveMetadata, const unsigned char* buffer, unsigned int size);
static SLINGA_ERROR Serial_Delete(DEVICE_TYPE deviceType, FLAGS flags, const char* filename);
static SLINGA_ERROR Serial_Format(DEVICE_TYPE deviceType);

DEVICE_HANDLER g_Serial_Handler = {0};

/**
 * @brief Registers the serial device's methods
 *
 * @param[in] deviceType must be DEVICE_SERIAL
 * @param[out] deviceHandler set to the device's handler table on success
 *
 * @return SLINGA_SUCCESS on success
 */
SLINGA_ERROR Serial_RegisterHandler(DEVICE_TYPE deviceType, PDEVICE_HANDLER* deviceHandler)
{
    if(deviceType != DEVICE_SERIAL)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    if(!deviceHandler)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    g_Serial_Handler.init = Serial_Init;
    g_Serial_Handler.fini = Serial_Fini;
    g_Serial_Handler.get_device_name = Serial_GetDeviceName;
    g_Serial_Handler.is_present = Serial_IsPresent;
    g_Serial_Handler.is_readable = Serial_IsReadable;
    g_Serial_Handler.is_writeable = Serial_IsWriteable;
    g_Serial_Handler.stat = Serial_Stat;
    g_Serial_Handler.list = Serial_List;
    g_Serial_Handler.query_file = Serial_QueryFile;
    g_Serial_Handler.read = Serial_Read;
    g_Serial_Handler.write = Serial_Write;
    g_Serial_Handler.delete = Serial_Delete;
    g_Serial_Handler.format = Serial_Format;

    *deviceHandler = &g_Serial_Handler;

    return SLINGA_SUCCESS;
}

/**
 * @brief Initializes the device. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_SERIAL
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Serial_Init(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_SERIAL)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Uninitializes the device. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_SERIAL
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Serial_Fini(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_SERIAL)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Gets the device's name. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_SERIAL
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Serial_GetDeviceName(DEVICE_TYPE deviceType, char** deviceName)
{
    UNUSED(deviceName);

    if(deviceType != DEVICE_SERIAL)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Checks whether the serial link is present. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_SERIAL
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Serial_IsPresent(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_SERIAL)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Checks whether saves can be read over the serial link. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_SERIAL
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Serial_IsReadable(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_SERIAL)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Checks whether saves can be written over the serial link. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_SERIAL
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Serial_IsWriteable(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_SERIAL)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Gets the free and used space. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_SERIAL
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Serial_Stat(DEVICE_TYPE deviceType, PBACKUP_STAT stat)
{
    UNUSED(stat);

    if(deviceType != DEVICE_SERIAL)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Lists the saves. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_SERIAL
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Serial_List(DEVICE_TYPE deviceType, FLAGS flags, PSAVE_METADATA saves, unsigned int numSaves, unsigned int* savesFound)
{
    UNUSED(flags);
    UNUSED(saves);
    UNUSED(numSaves);
    UNUSED(savesFound);

    if(deviceType != DEVICE_SERIAL)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Gets a save's metadata. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_SERIAL
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Serial_QueryFile(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, PSAVE_METADATA save)
{
    UNUSED(flags);
    UNUSED(filename);
    UNUSED(save);

    if(deviceType != DEVICE_SERIAL)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Reads a save. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_SERIAL
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Serial_Read(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, unsigned char* buffer, unsigned int size, unsigned int* bytesRead)
{
    UNUSED(flags);
    UNUSED(filename);
    UNUSED(buffer);
    UNUSED(size);
    UNUSED(bytesRead);

    if(deviceType != DEVICE_SERIAL)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Writes a save. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_SERIAL
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Serial_Write(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, const PSAVE_METADATA saveMetadata, const unsigned char* buffer, unsigned int size)
{
    UNUSED(flags);
    UNUSED(filename);
    UNUSED(saveMetadata);
    UNUSED(buffer);
    UNUSED(size);

    if(deviceType != DEVICE_SERIAL)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Deletes a save. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_SERIAL
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Serial_Delete(DEVICE_TYPE deviceType, FLAGS flags, const char* filename)
{
    UNUSED(flags);
    UNUSED(filename);

    if(deviceType != DEVICE_SERIAL)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Formats the device. Not supported yet
 *
 * @param[in] deviceType must be DEVICE_SERIAL
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Serial_Format(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_SERIAL)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

#endif
