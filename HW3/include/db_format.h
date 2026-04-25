#ifndef DB_FORMAT_H
#define DB_FORMAT_H

#define MAGIC_IDX       "IDX1"
#define MAGIC_PROC      "PRC1"
#define FORMAT_VERSION  1

#define SNAPSHOT_OPEN   0
#define SNAPSHOT_SEALED 1

#define MAX_PATH     512
#define MAX_LINK     256
#define MAX_COMM      16
#define MAX_CMDLINE  256

typedef struct {
    char          magic[4];
    unsigned int  format_version;
    unsigned long snapshot_id;
    unsigned char snapshot_state;
    unsigned char _pad[3];
    unsigned int  active_writers;
    unsigned int  record_count;
    unsigned char _reserved[40];
} DbHeader;

typedef struct {
    char          abs_path[MAX_PATH];
    unsigned long size;
    long          mtime;
    unsigned int  checksum;
    unsigned long st_dev;
    unsigned long st_ino;
    unsigned char type;
    char          link_target[MAX_LINK];
    unsigned char _pad[2];
} FileRecord;

typedef struct {
    unsigned int  pid;
    unsigned int  ppid;
    char          state;
    char          comm[MAX_COMM];
    char          cmdline[MAX_CMDLINE];
    unsigned long rss;
    unsigned long utime;
    unsigned long stime;
    unsigned char _pad[6];
} ProcRecord;

#endif