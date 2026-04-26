#ifndef DB_UTILS_H
#define DB_UTILS_H

#include "db_format.h"


int db_open(const char *path);

int db_read_header(int fd, DbHeader *h);

int db_write_header(int fd, DbHeader *h);

int db_lock(int fd, long offset, long len);

int db_unlock(int fd, long offset, long len);

unsigned int db_crc32(const char *filepath);

int db_header_valid(DbHeader *h, const char *magic_asteptat);

#endif