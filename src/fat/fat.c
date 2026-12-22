#include "fat/fat.h"

#include <stddef.h>

#include "drivers/printf.h"

#define FAT_SECTOR_SIZE 512u
#define FAT_MAX_TABLE_SIZE (128u * 1024u)
#define FAT_MAX_FILE_HANDLES 10
#define FAT_ROOT_HANDLE (-1)
#define FAT_MAX_PATH_SIZE 256

typedef struct __attribute__((packed)) {
    uint8_t jump[3];
    uint8_t oem[8];
    uint16_t bytes_per_sector;
    uint8_t sectors_per_cluster;
    uint16_t reserved_sectors;
    uint8_t fat_count;
    uint16_t root_entry_count;
    uint16_t total_sectors_16;
    uint8_t media;
    uint16_t sectors_per_fat_16;
    uint16_t sectors_per_track;
    uint16_t heads;
    uint32_t hidden_sectors;
    uint32_t total_sectors_32;
} FAT_BootSector;

typedef struct {
    uint8_t buffer[FAT_SECTOR_SIZE];
    FAT_File public;
    bool opened;
    bool fixed_root;
    bool buffer_valid;
    uint32_t first_cluster;
    uint32_t current_cluster;
    uint32_t current_sector_in_cluster;
} FAT_FileData;

typedef struct {
    union {
        FAT_BootSector boot_sector;
        uint8_t boot_sector_bytes[FAT_SECTOR_SIZE];
    } bs;
    FAT_FileData root_directory;
    FAT_FileData opened_files[FAT_MAX_FILE_HANDLES];
} FAT_Data;

static FAT_Data g_data;
static uint8_t g_fat_table[FAT_MAX_TABLE_SIZE];
static uint32_t g_fat_size_bytes;
static uint32_t g_data_start_lba;
static uint32_t g_root_directory_lba;
static uint32_t g_cluster_count;
static uint8_t g_fat_type;
static bool g_mounted;

static void fat_zero(void *buffer, size_t size)
{
    uint8_t *bytes = buffer;

    for (size_t i = 0; i < size; i++) {
        bytes[i] = 0;
    }
}

static void fat_copy(void *destination, const void *source, size_t size)
{
    uint8_t *dst = destination;
    const uint8_t *src = source;

    for (size_t i = 0; i < size; i++) {
        dst[i] = src[i];
    }
}

static char fat_upper(char character)
{
    if (character >= 'a' && character <= 'z') {
        return (char)(character - 'a' + 'A');
    }
    return character;
}

static bool fat_read_sector(DISK *disk, uint32_t lba, uint8_t *buffer)
{
    return Disk_Read_Sectors(disk, lba, 1, buffer);
}

static bool fat_is_end_cluster(uint32_t cluster)
{
    if (g_fat_type == 12) {
        return cluster >= 0x0FF8;
    }
    return cluster >= 0xFFF8;
}

static bool fat_is_valid_cluster(uint32_t cluster)
{
    return cluster >= 2 && cluster < g_cluster_count + 2;
}

static uint32_t fat_cluster_to_lba(uint32_t cluster)
{
    if (!fat_is_valid_cluster(cluster)) {
        return UINT32_MAX;
    }
    return g_data_start_lba +
           (cluster - 2) * g_data.bs.boot_sector.sectors_per_cluster;
}

static uint32_t fat_next_cluster(uint32_t cluster)
{
    uint32_t index;
    uint16_t value;

    if (g_fat_type == 12) {
        index = cluster + cluster / 2;
        if (index + 1 >= g_fat_size_bytes) {
            return UINT32_MAX;
        }
        value = (uint16_t)g_fat_table[index] |
                ((uint16_t)g_fat_table[index + 1] << 8);
        return cluster & 1 ? value >> 4 : value & 0x0FFF;
    }

    index = cluster * 2;
    if (index + 1 >= g_fat_size_bytes) {
        return UINT32_MAX;
    }
    return (uint16_t)g_fat_table[index] |
           ((uint16_t)g_fat_table[index + 1] << 8);
}

static FAT_FileData *fat_get_file_data(FAT_File *file)
{
    if (file == 0) {
        return 0;
    }
    if (file->Handle == FAT_ROOT_HANDLE) {
        return &g_data.root_directory;
    }
    if (file->Handle < 0 || file->Handle >= FAT_MAX_FILE_HANDLES) {
        return 0;
    }

    FAT_FileData *file_data = &g_data.opened_files[file->Handle];
    return file_data->opened ? file_data : 0;
}

static bool fat_read_next_sector(DISK *disk, FAT_FileData *file_data)
{
    uint32_t lba;

    if (file_data->fixed_root) {
        if (file_data->public.Position >= file_data->public.Size) {
            file_data->buffer_valid = false;
            return false;
        }
        file_data->current_cluster++;
        lba = file_data->current_cluster;
    } else {
        if (++file_data->current_sector_in_cluster >=
            g_data.bs.boot_sector.sectors_per_cluster) {
            file_data->current_sector_in_cluster = 0;
            file_data->current_cluster =
                fat_next_cluster(file_data->current_cluster);
            if (file_data->current_cluster == UINT32_MAX ||
                (file_data->current_cluster < 2 &&
                 !fat_is_end_cluster(file_data->current_cluster)) ||
                (!fat_is_end_cluster(file_data->current_cluster) &&
                 file_data->current_cluster >= g_cluster_count + 2)) {
                printf_("FAT: invalid cluster chain\n");
                file_data->buffer_valid = false;
                return false;
            }
            if (fat_is_end_cluster(file_data->current_cluster)) {
                if (!file_data->public.IsDirectory) {
                    printf_("FAT: file cluster chain ended early\n");
                }
                file_data->buffer_valid = false;
                return false;
            }
        }

        lba = fat_cluster_to_lba(file_data->current_cluster);
        if (lba == UINT32_MAX) {
            file_data->buffer_valid = false;
            return false;
        }
        lba += file_data->current_sector_in_cluster;
    }

    file_data->buffer_valid = fat_read_sector(disk, lba, file_data->buffer);
    if (!file_data->buffer_valid) {
        printf_("FAT: sector read failed at LBA %u\n",
                (unsigned int)lba);
    }
    return file_data->buffer_valid;
}

bool FAT_Init(DISK *disk)
{
    FAT_BootSector *boot_sector;
    uint32_t total_sectors;
    uint32_t root_directory_bytes;
    uint32_t fat_size_bytes;
    uint32_t data_sectors;

    g_mounted = false;
    fat_zero(&g_data, sizeof(g_data));

    if (disk == 0 ||
        !fat_read_sector(disk, 0, g_data.bs.boot_sector_bytes)) {
        printf_("FAT: unable to read volume boot sector\n");
        return false;
    }

    boot_sector = &g_data.bs.boot_sector;
    if (g_data.bs.boot_sector_bytes[510] != 0x55 ||
        g_data.bs.boot_sector_bytes[511] != 0xAA ||
        boot_sector->bytes_per_sector != FAT_SECTOR_SIZE ||
        boot_sector->sectors_per_cluster == 0 ||
        boot_sector->sectors_per_cluster > 128 ||
        (boot_sector->sectors_per_cluster &
         (boot_sector->sectors_per_cluster - 1)) != 0 ||
        boot_sector->reserved_sectors == 0 ||
        boot_sector->fat_count == 0 || boot_sector->fat_count > 2 ||
        boot_sector->sectors_per_fat_16 == 0 ||
        boot_sector->root_entry_count == 0) {
        printf_("FAT: unsupported or invalid FAT12/16 volume\n");
        return false;
    }

    total_sectors = boot_sector->total_sectors_16 != 0
                        ? boot_sector->total_sectors_16
                        : boot_sector->total_sectors_32;
    if (total_sectors == 0) {
        printf_("FAT: volume has no sectors\n");
        return false;
    }
    root_directory_bytes =
        (uint32_t)boot_sector->root_entry_count *
        sizeof(FAT_DirectoryEntry);
    uint32_t root_directory_sectors =
        (root_directory_bytes + FAT_SECTOR_SIZE - 1) / FAT_SECTOR_SIZE;
    uint64_t root_lba = (uint64_t)boot_sector->reserved_sectors +
        (uint64_t)boot_sector->fat_count *
            boot_sector->sectors_per_fat_16;
    uint64_t data_lba = root_lba + root_directory_sectors;
    if (data_lba > UINT32_MAX || data_lba >= total_sectors) {
        printf_("FAT: invalid volume layout\n");
        return false;
    }
    g_root_directory_lba = (uint32_t)root_lba;
    g_data_start_lba = (uint32_t)data_lba;

    if (total_sectors <= g_data_start_lba) {
        printf_("FAT: invalid volume size\n");
        return false;
    }

    data_sectors = total_sectors - g_data_start_lba;
    g_cluster_count = data_sectors / boot_sector->sectors_per_cluster;
    if (g_cluster_count < 4085) {
        g_fat_type = 12;
    } else if (g_cluster_count < 65525) {
        g_fat_type = 16;
    } else {
        printf_("FAT: only FAT12 and FAT16 volumes are supported\n");
        return false;
    }

    fat_size_bytes =
        (uint32_t)boot_sector->sectors_per_fat_16 * FAT_SECTOR_SIZE;
    uint32_t required_fat_bytes = g_fat_type == 12
        ? ((g_cluster_count + 2) * 3 + 1) / 2
        : (g_cluster_count + 2) * 2;
    if (fat_size_bytes > FAT_MAX_TABLE_SIZE ||
        fat_size_bytes < required_fat_bytes) {
        printf_("FAT: FAT table is too large\n");
        return false;
    }

    for (uint32_t offset = 0;
         offset < boot_sector->sectors_per_fat_16;) {
        uint32_t remaining = boot_sector->sectors_per_fat_16 - offset;
        uint8_t count = remaining > UINT8_MAX ? UINT8_MAX : (uint8_t)remaining;
        if (!Disk_Read_Sectors(
                disk,
                boot_sector->reserved_sectors + offset,
                count,
                g_fat_table + offset * FAT_SECTOR_SIZE)) {
            printf_("FAT: unable to read FAT table\n");
            return false;
        }
        offset += count;
    }
    g_fat_size_bytes = fat_size_bytes;

    if (g_fat_table[0] != boot_sector->media ||
        g_fat_table[1] != 0xFF || g_fat_table[2] != 0xFF ||
        (g_fat_type == 16 && g_fat_table[3] != 0xFF)) {
        printf_("FAT: invalid reserved FAT entries\n");
        return false;
    }

    FAT_FileData *root = &g_data.root_directory;
    root->public.Handle = FAT_ROOT_HANDLE;
    root->public.IsDirectory = true;
    root->public.Position = 0;
    root->public.Size = root_directory_bytes;
    root->opened = true;
    root->fixed_root = true;
    root->first_cluster = g_root_directory_lba;
    root->current_cluster = g_root_directory_lba;
    root->buffer_valid =
        fat_read_sector(disk, g_root_directory_lba, root->buffer);
    if (!root->buffer_valid) {
        printf_("FAT: unable to read root directory\n");
        return false;
    }

    g_mounted = true;
    printf_("FAT%u volume mounted (%u clusters)\n",
            (unsigned int)g_fat_type, (unsigned int)g_cluster_count);
    return true;
}

static FAT_File *fat_open_entry(DISK *disk, FAT_DirectoryEntry *entry)
{
    int handle = -1;
    bool is_directory =
        (entry->Attributes & FAT_ATTRIBUTE_DIRECTORY) != 0;
    uint32_t first_cluster =
        entry->FirstClusterLow | ((uint32_t)entry->FirstClusterHigh << 16);

    for (int i = 0; i < FAT_MAX_FILE_HANDLES; i++) {
        if (!g_data.opened_files[i].opened) {
            handle = i;
            break;
        }
    }
    if (handle < 0) {
        printf_("FAT: no free file handles\n");
        return 0;
    }
    if ((is_directory || entry->Size != 0) &&
        (first_cluster < 2 || first_cluster >= g_cluster_count + 2)) {
        printf_("FAT: invalid file cluster\n");
        return 0;
    }

    FAT_FileData *file_data = &g_data.opened_files[handle];
    fat_zero(file_data, sizeof(*file_data));
    file_data->public.Handle = handle;
    file_data->public.IsDirectory = is_directory;
    file_data->public.Position = 0;
    file_data->public.Size = entry->Size;
    file_data->opened = true;
    file_data->first_cluster = first_cluster;
    file_data->current_cluster = first_cluster;

    if (is_directory || entry->Size != 0) {
        uint32_t lba = fat_cluster_to_lba(first_cluster);
        if (lba == UINT32_MAX ||
            !fat_read_sector(disk, lba, file_data->buffer)) {
            file_data->opened = false;
            printf_("FAT: unable to read file data\n");
            return 0;
        }
        file_data->buffer_valid = true;
    }

    return &file_data->public;
}

uint32_t FAT_Read(DISK *disk, FAT_File *file, uint32_t byte_count,
                 void *data_out)
{
    FAT_FileData *file_data = fat_get_file_data(file);
    uint8_t *output = data_out;
    uint32_t bytes_read = 0;

    if (!g_mounted || disk == 0 || file_data == 0 ||
        (byte_count != 0 && data_out == 0)) {
        return 0;
    }

    if (byte_count == 0 || !file_data->buffer_valid)
        return 0;

    if (file_data->fixed_root || !file->IsDirectory) {
        if (file->Position >= file->Size) {
            return 0;
        }
        uint32_t remaining = file->Size - file->Position;
        if (byte_count > remaining) {
            byte_count = remaining;
        }
    } else {
        /* FAT directories have no reliable length in their directory entry.
         * Bound traversal to one pass over the volume so a corrupt/cyclic
         * cluster chain cannot make directory scans run forever. */
        uint64_t capacity = (uint64_t)g_cluster_count *
                            g_data.bs.boot_sector.sectors_per_cluster *
                            FAT_SECTOR_SIZE;
        if (capacity > UINT32_MAX)
            capacity = UINT32_MAX;
        if (file->Position >= capacity)
            return 0;
        uint32_t remaining = (uint32_t)(capacity - file->Position);
        if (byte_count > remaining)
            byte_count = remaining;
    }

    while (bytes_read < byte_count) {
        uint32_t offset = file->Position % FAT_SECTOR_SIZE;
        uint32_t available = FAT_SECTOR_SIZE - offset;
        uint32_t count = byte_count - bytes_read;
        if (count > available) {
            count = available;
        }

        fat_copy(output + bytes_read, file_data->buffer + offset, count);
        file->Position += count;
        bytes_read += count;

        if (offset + count == FAT_SECTOR_SIZE) {
            bool at_end = (file_data->fixed_root || !file->IsDirectory) &&
                          file->Position >= file->Size;
            if (!at_end && !fat_read_next_sector(disk, file_data)) {
                break;
            }
        }
    }

    return bytes_read;
}

bool FAT_ReadEntry(DISK *disk, FAT_File *file,
                   FAT_DirectoryEntry *dir_entry)
{
    return dir_entry != 0 &&
           FAT_Read(disk, file, sizeof(*dir_entry), dir_entry) ==
               sizeof(*dir_entry);
}

void FAT_Close(FAT_File *file)
{
    FAT_FileData *file_data = fat_get_file_data(file);

    if (file_data == 0) {
        return;
    }
    if (file->Handle == FAT_ROOT_HANDLE) {
        file->Position = 0;
        file_data->current_cluster = g_root_directory_lba;
        file_data->current_sector_in_cluster = 0;
        file_data->buffer_valid = false;
        return;
    }

    file_data->opened = false;
}

static bool fat_make_short_name(const char *name, uint8_t short_name[11])
{
    size_t base_length = 0;
    size_t extension_length = 0;
    bool in_extension = false;

    for (size_t i = 0; i < 11; i++) {
        short_name[i] = ' ';
    }

    if (name[0] == '.' && name[1] == '\0') {
        short_name[0] = '.';
        return true;
    }
    if (name[0] == '.' && name[1] == '.' && name[2] == '\0') {
        short_name[0] = '.';
        short_name[1] = '.';
        return true;
    }

    while (*name != '\0') {
        char character = *name++;
        if (character == '.') {
            if (in_extension || base_length == 0) {
                return false;
            }
            in_extension = true;
            continue;
        }
        if (character == '/' || character == '\\' || character == ' ' ||
            character < 0x21 || character == '"' || character == '*' ||
            character == '+' || character == ',' || character == ':' ||
            character == ';' || character == '<' || character == '=' ||
            character == '>' || character == '?' || character == '[' ||
            character == ']' || character == '|') {
            return false;
        }

        if (in_extension) {
            if (extension_length == 3) {
                return false;
            }
            short_name[8 + extension_length++] =
                (uint8_t)fat_upper(character);
        } else {
            if (base_length == 8) {
                return false;
            }
            short_name[base_length++] = (uint8_t)fat_upper(character);
        }
    }

    return base_length != 0;
}

static bool fat_find_file(DISK *disk, FAT_File *directory,
                          const char *name,
                          FAT_DirectoryEntry *entry_out)
{
    uint8_t short_name[11];
    FAT_DirectoryEntry entry;

    if (!fat_make_short_name(name, short_name)) {
        return false;
    }

    while (FAT_ReadEntry(disk, directory, &entry)) {
        if (entry.Name[0] == 0) {
            return false;
        }
        if (entry.Name[0] == 0xE5 ||
            entry.Attributes == FAT_ATTRIBUTE_LFN ||
            (entry.Attributes & FAT_ATTRIBUTE_VOLUME_ID) != 0) {
            continue;
        }

        bool matches = true;
        for (size_t i = 0; i < sizeof(short_name); i++) {
            if (short_name[i] != entry.Name[i]) {
                matches = false;
                break;
            }
        }
        if (matches) {
            *entry_out = entry;
            return true;
        }
    }

    return false;
}

FAT_File *FAT_Open(DISK *disk, const char *path)
{
    char name[FAT_MAX_PATH_SIZE];
    FAT_File *current;

    if (!g_mounted || disk == 0 || path == 0) {
        return 0;
    }
    current = &g_data.root_directory.public;
    FAT_Close(current);
    g_data.root_directory.buffer_valid =
        fat_read_sector(disk, g_root_directory_lba,
                        g_data.root_directory.buffer);
    if (!g_data.root_directory.buffer_valid) {
        return 0;
    }

    while (*path == '/') {
        path++;
    }
    if (*path == '\0') {
        return current;
    }

    while (*path != '\0') {
        size_t length = 0;
        bool more_components;

        while (*path != '\0' && *path != '/') {
            if (length + 1 >= sizeof(name)) {
                FAT_Close(current);
                return 0;
            }
            name[length++] = *path++;
        }
        name[length] = '\0';
        while (*path == '/') {
            path++;
        }
        more_components = *path != '\0';

        FAT_DirectoryEntry entry;
        if (!fat_find_file(disk, current, name, &entry)) {
            FAT_Close(current);
            printf_("FAT: %s not found\n", name);
            return 0;
        }
        if (more_components &&
            (entry.Attributes & FAT_ATTRIBUTE_DIRECTORY) == 0) {
            FAT_Close(current);
            printf_("FAT: %s is not a directory\n", name);
            return 0;
        }

        FAT_Close(current);
        current = fat_open_entry(disk, &entry);
        if (current == 0) {
            return 0;
        }
    }

    return current;
}
