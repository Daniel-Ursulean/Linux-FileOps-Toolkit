#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include "../include/db_format.h"
#include "../include/db_utils.h"


int db_open(const char *path)
{
    int fd = open(path, O_RDWR | O_CREAT, 0644);
    if (fd == -1) 
    {
        perror("db_open: nu pot deschide fisierul");
        return -1;
    }
    return fd;
}


int db_read_header(int fd, DbHeader *h)
{
    /* ne pozitionam la inceputul fisierului */
    if (lseek(fd, 0, SEEK_SET) == -1) 
    {
        perror("db_read_header: eroare la lseek");
        return -1;
    }

    if (read(fd, h, sizeof(DbHeader)) != sizeof(DbHeader)) 
    {
        perror("db_read_header: eroare la citire");
        return -1;
    }
    return 0;
}

int db_write_header(int fd, DbHeader *h)
{
    /* ne pozitionam la inceputul fisierului */
    if (lseek(fd, 0, SEEK_SET) == -1) 
    {
        perror("db_write_header: eroare la lseek");
        return -1;
    }

    if (write(fd, h, sizeof(DbHeader)) != sizeof(DbHeader)) 
    {
        perror("db_write_header: eroare la scriere");
        return -1;
    }
    return 0;
}


int db_lock(int fd, long offset, long len)
{
    struct flock fl;

    fl.l_type   = F_WRLCK;
    fl.l_whence = SEEK_SET;
    fl.l_start  = offset;
    fl.l_len    = len;

    if (fcntl(fd, F_SETLKW, &fl) == -1) 
    {
        perror("db_lock: eroare la blocare");
        return -1;
    }
    return 0;
}

int db_unlock(int fd, long offset, long len)
{
    struct flock fl;

    fl.l_type   = F_UNLCK;
    fl.l_whence = SEEK_SET;
    fl.l_start  = offset;
    fl.l_len    = len;

    if (fcntl(fd, F_SETLK, &fl) == -1) 
    {
        perror("db_unlock: eroare la deblocare");
        return -1;
    }
    return 0;
}

static unsigned int crc32_tabla[256];
static int tabla_initializata = 0;

static void init_crc32_tabla()
{
    int i, j;
    unsigned int crc;

    for (i = 0; i < 256; i++) 
    {
        crc = i;
        for (j = 0; j < 8; j++) 
        {
            if (crc & 1)
                crc = (crc >> 1) ^ 0xEDB88320;
            else
                crc >>= 1;
        }
        crc32_tabla[i] = crc;
    }
    tabla_initializata = 1;
}

unsigned int db_crc32(const char *filepath)
{
    if (!tabla_initializata)
        init_crc32_tabla();

    FILE *f = fopen(filepath, "rb");
    if (f == NULL)
        return 0;

    unsigned int crc = 0xFFFFFFFF;
    unsigned char buffer[4096];
    int cititi;

    while ((cititi = fread(buffer, 1, sizeof(buffer), f)) > 0) 
    {
        int i;
        for (i = 0; i < cititi; i++)
            crc = (crc >> 8) ^ crc32_tabla[(crc ^ buffer[i]) & 0xFF];
    }

    fclose(f);
    return crc ^ 0xFFFFFFFF;
}


int db_header_valid(DbHeader *h, const char *magic_asteptat)
{
    if (strncmp(h->magic, magic_asteptat, 4) != 0)
        return 0;
    if (h->format_version != FORMAT_VERSION)
        return 0;
    return 1;
}// test
// test
// test
