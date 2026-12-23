/** @file cd.c
 *
 *  @author Slinga
 *  @brief CD file system device: read-only .BUP saves from the CD's SATSAVES folder
 *  @bug Expects the current CD directory to be the root when called (like SGC 3.x).
 */
#include "cd.h"

#include <stdbool.h>

#ifdef INCLUDE_CD

#include <jo/jo.h>

//
// .BUP header layout (Cafe-Alpha's vmem format, 64 bytes, big-endian).
// Read by offset instead of through a packed struct.
//

#define BUP_MAGIC               "Vmem"  ///< @brief First 4 bytes of every .BUP file
#define BUP_MAGIC_SIZE          (4)     ///< @brief Size in bytes of the magic
#define BUP_OFFSET_SAVENAME     (16)    ///< @brief Save name, 12 bytes, not always NULL terminated
#define BUP_SAVENAME_SIZE       (12)    ///< @brief Size in bytes of the save name field
#define BUP_OFFSET_COMMENT      (28)    ///< @brief Save comment, 11 bytes
#define BUP_COMMENT_SIZE        (11)    ///< @brief Size in bytes of the comment field
#define BUP_OFFSET_LANGUAGE     (39)    ///< @brief Language, 1 byte
#define BUP_OFFSET_DATE         (40)    ///< @brief Timestamp, 4 bytes
#define BUP_OFFSET_DATA_SIZE    (44)    ///< @brief Size of the save data, 4 bytes
#define BUP_OFFSET_BLOCK_SIZE   (48)    ///< @brief Number of blocks, 2 bytes

#define BUP_EXTENSION           ".BUP"  ///< @brief Only files with this extension are listed
#define BUP_EXTENSION_SIZE      (4)     ///< @brief Length of the extension

#define CD_BLOCK_SIZE           (64)    ///< @brief The CD has no blocks: libslinga's convention is 64

//
// Device methods, only reached through the DEVICE_HANDLER table
//

static SLINGA_ERROR Cd_Init(DEVICE_TYPE deviceType);
static SLINGA_ERROR Cd_Fini(DEVICE_TYPE deviceType);
static SLINGA_ERROR Cd_GetDeviceName(DEVICE_TYPE deviceType, char** deviceName);
static SLINGA_ERROR Cd_IsPresent(DEVICE_TYPE deviceType);
static SLINGA_ERROR Cd_IsReadable(DEVICE_TYPE deviceType);
static SLINGA_ERROR Cd_IsWriteable(DEVICE_TYPE deviceType);
static SLINGA_ERROR Cd_Stat(DEVICE_TYPE deviceType, PBACKUP_STAT stat);
static SLINGA_ERROR Cd_List(DEVICE_TYPE deviceType, FLAGS flags, PSAVE_METADATA saves, unsigned int numSaves, unsigned int* savesFound);
static SLINGA_ERROR Cd_QueryFile(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, PSAVE_METADATA save);
static SLINGA_ERROR Cd_Read(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, unsigned char* buffer, unsigned int size, unsigned int* bytesRead);
static SLINGA_ERROR Cd_Write(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, const PSAVE_METADATA saveMetadata, const unsigned char* buffer, unsigned int size);
static SLINGA_ERROR Cd_Delete(DEVICE_TYPE deviceType, FLAGS flags, const char* filename);
static SLINGA_ERROR Cd_Format(DEVICE_TYPE deviceType);

//
// Helpers
//

static SLINGA_ERROR loadCache(void);
static SLINGA_ERROR readHeader(const char* filename, PSAVE_METADATA save);
static SLINGA_ERROR parseHeader(const unsigned char* header, const char* filename, PSAVE_METADATA save);
static bool isValidFilename(const char* filename);
static bool hasBupExtension(const char* filename);
static unsigned int readBigEndian32(const unsigned char* data);
static unsigned short readBigEndian16(const unsigned char* data);
static void copyBytes(char* dest, const unsigned char* src, unsigned int srcSize, unsigned int destSize);
static void copyString(char* dest, const char* src, unsigned int destSize);
static void copyMetadata(PSAVE_METADATA dest, const SAVE_METADATA* src);

//
// The CD can't change while SGC runs, so the list is read once and kept
// (SGC 3.x did the same: a big SATSAVES folder takes a while to read)
//

static SAVE_METADATA g_Cd_Cache[MAX_SAVES] = {0};
static unsigned int g_Cd_CacheCount = 0;
static bool g_Cd_CacheLoaded = false;

DEVICE_HANDLER g_Cd_Handler = {0};

/**
 * @brief Registers the CD device's methods
 *
 * @param[in] deviceType must be DEVICE_CD
 * @param[out] deviceHandler set to the device's handler table on success
 *
 * @return SLINGA_SUCCESS on success
 */
SLINGA_ERROR Cd_RegisterHandler(DEVICE_TYPE deviceType, PDEVICE_HANDLER* deviceHandler)
{
    if(deviceType != DEVICE_CD)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    if(!deviceHandler)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    g_Cd_Handler.init = Cd_Init;
    g_Cd_Handler.fini = Cd_Fini;
    g_Cd_Handler.get_device_name = Cd_GetDeviceName;
    g_Cd_Handler.is_present = Cd_IsPresent;
    g_Cd_Handler.is_readable = Cd_IsReadable;
    g_Cd_Handler.is_writeable = Cd_IsWriteable;
    g_Cd_Handler.stat = Cd_Stat;
    g_Cd_Handler.list = Cd_List;
    g_Cd_Handler.query_file = Cd_QueryFile;
    g_Cd_Handler.read = Cd_Read;
    g_Cd_Handler.write = Cd_Write;
    g_Cd_Handler.delete = Cd_Delete;
    g_Cd_Handler.format = Cd_Format;

    *deviceHandler = &g_Cd_Handler;

    return SLINGA_SUCCESS;
}

/**
 * @brief Initializes the device. Nothing to do
 *
 * @param[in] deviceType must be DEVICE_CD
 *
 * @return SLINGA_SUCCESS on success
 */
static SLINGA_ERROR Cd_Init(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_CD)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_SUCCESS;
}

/**
 * @brief Uninitializes the device. Drops the cached list
 *
 * @param[in] deviceType must be DEVICE_CD
 *
 * @return SLINGA_SUCCESS on success
 */
static SLINGA_ERROR Cd_Fini(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_CD)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    g_Cd_CacheCount = 0;
    g_Cd_CacheLoaded = false;

    return SLINGA_SUCCESS;
}

/**
 * @brief Gets the device's name
 *
 * @param[in] deviceType must be DEVICE_CD
 * @param[out] deviceName set to the device's name on success
 *
 * @return SLINGA_SUCCESS on success
 */
static SLINGA_ERROR Cd_GetDeviceName(DEVICE_TYPE deviceType, char** deviceName)
{
    if(deviceType != DEVICE_CD)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    if(!deviceName)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    *deviceName = "CD Memory";

    return SLINGA_SUCCESS;
}

/**
 * @brief The CD is always present: the program runs from it (same as SGC 3.x)
 *
 * @param[in] deviceType must be DEVICE_CD
 *
 * @return SLINGA_SUCCESS
 */
static SLINGA_ERROR Cd_IsPresent(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_CD)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    g_Context.isPresent[deviceType] = true;

    return SLINGA_SUCCESS;
}

/**
 * @brief The saves can be read
 *
 * @param[in] deviceType must be DEVICE_CD
 *
 * @return SLINGA_SUCCESS
 */
static SLINGA_ERROR Cd_IsReadable(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_CD)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_SUCCESS;
}

/**
 * @brief The device is read-only
 *
 * @param[in] deviceType must be DEVICE_CD
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Cd_IsWriteable(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_CD)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Reports the space used by the saves, with no free space
 *
 * @param[in] deviceType must be DEVICE_CD
 * @param[out] stat filled out on success
 *
 * @return SLINGA_SUCCESS on success
 */
static SLINGA_ERROR Cd_Stat(DEVICE_TYPE deviceType, PBACKUP_STAT stat)
{
    SLINGA_ERROR result = SLINGA_SUCCESS;
    unsigned int totalBytes = 0;
    unsigned int i = 0;

    if(deviceType != DEVICE_CD)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    if(!stat)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    result = loadCache();
    if(result != SLINGA_SUCCESS)
    {
        return result;
    }

    for(i = 0; i < g_Cd_CacheCount; i++)
    {
        totalBytes += g_Cd_Cache[i].data_size;
    }

    stat->total_bytes = totalBytes;
    stat->block_size = CD_BLOCK_SIZE;
    stat->total_blocks = (totalBytes + CD_BLOCK_SIZE - 1) / CD_BLOCK_SIZE;
    stat->free_bytes = 0;
    stat->free_blocks = 0;
    stat->max_saves_possible = MAX_SAVES;

    return SLINGA_SUCCESS;
}

/**
 * @brief Lists the .BUP saves in the CD's SATSAVES folder
 *
 * @param[in] deviceType must be DEVICE_CD
 * @param[in] flags unused
 * @param[out] saves the saves' metadata on success
 * @param[in] numSaves size in elements of saves
 * @param[out] savesFound number of saves on the CD
 *
 * @return SLINGA_SUCCESS on success, SLINGA_BUFFER_TOO_SMALL if saves holds fewer than *savesFound (the first numSaves are filled out)
 */
static SLINGA_ERROR Cd_List(DEVICE_TYPE deviceType, FLAGS flags, PSAVE_METADATA saves, unsigned int numSaves, unsigned int* savesFound)
{
    SLINGA_ERROR result = SLINGA_SUCCESS;
    unsigned int count = 0;
    unsigned int i = 0;

    UNUSED(flags);

    if(deviceType != DEVICE_CD)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    if(!saves || !savesFound)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    *savesFound = 0;

    result = loadCache();
    if(result != SLINGA_SUCCESS)
    {
        return result;
    }

    count = LIBSLINGA_MIN(numSaves, g_Cd_CacheCount);
    for(i = 0; i < count; i++)
    {
        copyMetadata(&saves[i], &g_Cd_Cache[i]);
    }

    *savesFound = g_Cd_CacheCount;

    if(numSaves < g_Cd_CacheCount)
    {
        return SLINGA_BUFFER_TOO_SMALL;
    }

    return SLINGA_SUCCESS;
}

/**
 * @brief Gets a save's metadata from its .BUP header
 *
 * @param[in] deviceType must be DEVICE_CD
 * @param[in] flags unused
 * @param[in] filename .BUP file in the SATSAVES folder
 * @param[out] save the save's metadata on success
 *
 * @return SLINGA_SUCCESS on success, SLINGA_NOT_FOUND if there's no such file
 */
static SLINGA_ERROR Cd_QueryFile(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, PSAVE_METADATA save)
{
    SLINGA_ERROR result = SLINGA_SUCCESS;
    bool isValid = false;
    bool changedDirectory = false;

    UNUSED(flags);

    if(deviceType != DEVICE_CD)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    if(!filename || !save)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    isValid = isValidFilename(filename);
    if(!isValid)
    {
        return SLINGA_NOT_FOUND;
    }

    changedDirectory = jo_fs_cd(SAVES_DIRECTORY);
    if(!changedDirectory)
    {
        return SLINGA_NOT_FOUND;
    }

    result = readHeader(filename, save);

    jo_fs_cd(JO_PARENT_DIR);

    return result;
}

/**
 * @brief Reads a save's data (the .BUP file without its 64-byte header, like
 * the other devices: the metadata comes from List or QueryFile)
 *
 * @param[in] deviceType must be DEVICE_CD
 * @param[in] flags unused
 * @param[in] filename .BUP file in the SATSAVES folder
 * @param[out] buffer the save data on success
 * @param[in] size size in bytes of buffer
 * @param[out] bytesRead number of bytes of save data read on success
 *
 * @return SLINGA_SUCCESS on success
 */
static SLINGA_ERROR Cd_Read(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, unsigned char* buffer, unsigned int size, unsigned int* bytesRead)
{
    SLINGA_ERROR result = SLINGA_SUCCESS;
    jo_file file = {0};
    unsigned char header[CD_BUP_HEADER_SIZE] = {0};
    SAVE_METADATA save = {0};
    unsigned int fileDataSize = 0;
    unsigned int dataSize = 0;
    bool isValid = false;
    bool changedDirectory = false;
    bool opened = false;
    int got = 0;

    UNUSED(flags);

    if(deviceType != DEVICE_CD)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    if(!filename || !buffer || !size || !bytesRead)
    {
        return SLINGA_INVALID_PARAMETER;
    }

    *bytesRead = 0;

    isValid = isValidFilename(filename);
    if(!isValid)
    {
        return SLINGA_NOT_FOUND;
    }

    changedDirectory = jo_fs_cd(SAVES_DIRECTORY);
    if(!changedDirectory)
    {
        return SLINGA_NOT_FOUND;
    }

    opened = jo_fs_open(&file, filename);
    if(!opened)
    {
        result = SLINGA_NOT_FOUND;
        goto cleanup;
    }

    got = jo_fs_read_next_bytes(&file, (char*)header, sizeof(header));
    if(got != (int)sizeof(header))
    {
        result = SLINGA_CD_INVALID_BUP_HEADER;
        goto cleanup;
    }

    result = parseHeader(header, filename, &save);
    if(result != SLINGA_SUCCESS)
    {
        goto cleanup;
    }

    // trust the file's size over the header's data size (SGC 3.x didn't check them against each other either)
    fileDataSize = 0;
    if(file.size > CD_BUP_HEADER_SIZE)
    {
        fileDataSize = (unsigned int)file.size - CD_BUP_HEADER_SIZE;
    }

    dataSize = LIBSLINGA_MIN(save.data_size, fileDataSize);
    if(dataSize > MAX_SAVE_SIZE)
    {
        result = SLINGA_CD_INVALID_BUP_HEADER;
        goto cleanup;
    }

    if(size < dataSize)
    {
        result = SLINGA_BUFFER_TOO_SMALL;
        goto cleanup;
    }

    got = jo_fs_read_next_bytes(&file, (char*)buffer, dataSize);
    if(got != (int)dataSize)
    {
        result = SLINGA_CD_READ_FAILED;
        goto cleanup;
    }

    *bytesRead = dataSize;
    result = SLINGA_SUCCESS;

cleanup:
    if(opened)
    {
        jo_fs_close(&file);
    }

    jo_fs_cd(JO_PARENT_DIR);

    return result;
}

/**
 * @brief The device is read-only
 *
 * @return SLINGA_NOT_SUPPORTED
 */
static SLINGA_ERROR Cd_Write(DEVICE_TYPE deviceType, FLAGS flags, const char* filename, const PSAVE_METADATA saveMetadata, const unsigned char* buffer, unsigned int size)
{
    UNUSED(flags);
    UNUSED(filename);
    UNUSED(saveMetadata);
    UNUSED(buffer);
    UNUSED(size);

    if(deviceType != DEVICE_CD)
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
static SLINGA_ERROR Cd_Delete(DEVICE_TYPE deviceType, FLAGS flags, const char* filename)
{
    UNUSED(flags);
    UNUSED(filename);

    if(deviceType != DEVICE_CD)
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
static SLINGA_ERROR Cd_Format(DEVICE_TYPE deviceType)
{
    if(deviceType != DEVICE_CD)
    {
        return SLINGA_INVALID_DEVICE_TYPE;
    }

    return SLINGA_NOT_SUPPORTED;
}

/**
 * @brief Reads the .BUP headers of the SATSAVES folder once, into the cache.
 * Files that aren't .BUP, or whose header isn't valid, are skipped. A missing
 * SATSAVES folder means no saves. At most MAX_SAVES saves are kept
 *
 * @return SLINGA_SUCCESS on success
 */
static SLINGA_ERROR loadCache(void)
{
    jo_fs_dir_entry_info entry = {0};
    SLINGA_ERROR result = SLINGA_SUCCESS;
    bool changedDirectory = false;
    bool gotEntry = false;
    bool isBup = false;
    int i = 0;

    if(g_Cd_CacheLoaded)
    {
        return SLINGA_SUCCESS;
    }

    g_Cd_CacheCount = 0;

    changedDirectory = jo_fs_cd(SAVES_DIRECTORY);
    if(!changedDirectory)
    {
        // no SATSAVES folder: no saves
        g_Cd_CacheLoaded = true;
        return SLINGA_SUCCESS;
    }

    // the entries come from the directory jo_fs_cd() just read: no CD read until readHeader()
    for(i = 0; g_Cd_CacheCount < MAX_SAVES; i++)
    {
        gotEntry = jo_fs_get_dir_entry(i, &entry);
        if(!gotEntry)
        {
            break;
        }

        // skip ".", ".." and sub directories
        if(entry.is_directory)
        {
            continue;
        }

        isBup = hasBupExtension(entry.name);
        if(!isBup)
        {
            continue;
        }

        result = readHeader(entry.name, &g_Cd_Cache[g_Cd_CacheCount]);
        if(result != SLINGA_SUCCESS)
        {
            // not a valid .BUP file, skip it
            continue;
        }

        g_Cd_CacheCount++;
    }

    jo_fs_cd(JO_PARENT_DIR);

    g_Cd_CacheLoaded = true;

    return SLINGA_SUCCESS;
}

/**
 * @brief Reads a .BUP file's header from the current directory into save
 *
 * @param[in] filename .BUP file in the current directory
 * @param[out] save metadata on success
 *
 * @return SLINGA_SUCCESS on success
 */
static SLINGA_ERROR readHeader(const char* filename, PSAVE_METADATA save)
{
    jo_file file = {0};
    unsigned char header[CD_BUP_HEADER_SIZE] = {0};
    SLINGA_ERROR result = SLINGA_SUCCESS;
    bool opened = false;
    int got = 0;

    opened = jo_fs_open(&file, filename);
    if(!opened)
    {
        return SLINGA_NOT_FOUND;
    }

    got = jo_fs_read_next_bytes(&file, (char*)header, sizeof(header));
    if(got != (int)sizeof(header))
    {
        result = SLINGA_CD_INVALID_BUP_HEADER;
        goto cleanup;
    }

    result = parseHeader(header, filename, save);

cleanup:
    jo_fs_close(&file);

    return result;
}

/**
 * @brief Checks a .BUP header's magic and fills out save from it
 *
 * @param[in] header the file's first CD_BUP_HEADER_SIZE bytes
 * @param[in] filename the file's name on the CD
 * @param[out] save metadata on success
 *
 * @return SLINGA_SUCCESS on success, SLINGA_CD_INVALID_BUP_HEADER if the magic is wrong
 */
static SLINGA_ERROR parseHeader(const unsigned char* header, const char* filename, PSAVE_METADATA save)
{
    const char* magic = BUP_MAGIC;
    unsigned int i = 0;

    for(i = 0; i < BUP_MAGIC_SIZE; i++)
    {
        if(header[i] != (unsigned char)magic[i])
        {
            return SLINGA_CD_INVALID_BUP_HEADER;
        }
    }

    copyString(save->filename, filename, sizeof(save->filename));
    copyBytes(save->savename, &header[BUP_OFFSET_SAVENAME], BUP_SAVENAME_SIZE, sizeof(save->savename));
    copyBytes(save->comment, &header[BUP_OFFSET_COMMENT], BUP_COMMENT_SIZE, sizeof(save->comment));
    save->language = header[BUP_OFFSET_LANGUAGE];
    save->timestamp = readBigEndian32(&header[BUP_OFFSET_DATE]);
    save->data_size = readBigEndian32(&header[BUP_OFFSET_DATA_SIZE]);
    save->block_size = readBigEndian16(&header[BUP_OFFSET_BLOCK_SIZE]);

    return SLINGA_SUCCESS;
}

/**
 * @brief Checks that filename is a plain CD filename: not empty, no path, short enough
 *
 * @param[in] filename filename to check
 *
 * @return true if it can be a file in the SATSAVES folder
 */
static bool isValidFilename(const char* filename)
{
    unsigned int i = 0;

    for(i = 0; filename[i]; i++)
    {
        if(i >= JO_FS_MAX_FILENAME_LENGTH)
        {
            return false;
        }

        if(filename[i] == '/' || filename[i] == '\\')
        {
            return false;
        }
    }

    if(i == 0)
    {
        return false;
    }

    if(filename[0] == '.')
    {
        // ".", ".." and hidden names
        return false;
    }

    return true;
}

/**
 * @brief Checks whether filename ends with ".BUP" (CD names are upper case)
 *
 * @param[in] filename filename to check
 *
 * @return true if it does
 */
static bool hasBupExtension(const char* filename)
{
    const char* extension = BUP_EXTENSION;
    unsigned int length = 0;
    unsigned int start = 0;
    unsigned int i = 0;

    while(filename[length])
    {
        length++;
    }

    // a name is needed in front of the extension
    if(length <= BUP_EXTENSION_SIZE)
    {
        return false;
    }

    start = length - BUP_EXTENSION_SIZE;
    for(i = 0; i < BUP_EXTENSION_SIZE; i++)
    {
        if(filename[start + i] != extension[i])
        {
            return false;
        }
    }

    return true;
}

/**
 * @brief Reads a big-endian 32-bit value
 *
 * @param[in] data 4 bytes
 *
 * @return the value
 */
static unsigned int readBigEndian32(const unsigned char* data)
{
    return ((unsigned int)data[0] << 24) |
           ((unsigned int)data[1] << 16) |
           ((unsigned int)data[2] << 8) |
           (unsigned int)data[3];
}

/**
 * @brief Reads a big-endian 16-bit value
 *
 * @param[in] data 2 bytes
 *
 * @return the value
 */
static unsigned short readBigEndian16(const unsigned char* data)
{
    return (unsigned short)(((unsigned int)data[0] << 8) | (unsigned int)data[1]);
}

/**
 * @brief Copies a fixed-size field that may not be NULL terminated, stopping
 * at the first NULL, truncating to fit; dest is always NULL terminated
 *
 * @param[out] dest destination buffer
 * @param[in] src field to copy
 * @param[in] srcSize size in bytes of the field
 * @param[in] destSize size in bytes of dest, at least 1
 */
static void copyBytes(char* dest, const unsigned char* src, unsigned int srcSize, unsigned int destSize)
{
    unsigned int i = 0;

    for(i = 0; i < srcSize && i + 1 < destSize && src[i]; i++)
    {
        dest[i] = (char)src[i];
    }

    dest[i] = '\0';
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
 * @brief Copies one save's metadata field by field (no struct copy, which the
 * compiler may turn into a memcpy() call)
 *
 * @param[out] dest destination
 * @param[in] src metadata to copy
 */
static void copyMetadata(PSAVE_METADATA dest, const SAVE_METADATA* src)
{
    copyString(dest->filename, src->filename, sizeof(dest->filename));
    copyString(dest->savename, src->savename, sizeof(dest->savename));
    copyString(dest->comment, src->comment, sizeof(dest->comment));
    dest->language = src->language;
    dest->timestamp = src->timestamp;
    dest->data_size = src->data_size;
    dest->block_size = src->block_size;
}

#endif
