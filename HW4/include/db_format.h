#ifndef DB_FORMAT_H
#define DB_FORMAT_H

#define DB_MAGIC      "INV4"
#define DB_VERSION    1

#define MAX_PATH      512


typedef struct {
    char magic[4];            /* "INV4"                     */
    int  format_version;      /* versiunea formatului: 1    */
    int  complete;            /* 0 = in lucru, 1 = terminat */
    int  file_record_count;   /* numarul de fisiere gasite  */
    int  worker_count;        /* numarul de workeri folositi*/
} DbHeader;


typedef struct {
    char          path[MAX_PATH];
    unsigned long size;
    long          mtime;
    unsigned int  mode;
    unsigned int  uid;
    unsigned int  gid;
    unsigned char sha256[32];
} DbFileRecord;


typedef struct {
    int           worker_id;
    int           pid;
    int           exit_status;
    int           jobs_processed;
    int           files_emitted;
    unsigned long bytes_emitted;
    unsigned long wall_time_ms;
    unsigned long user_cpu_us;
    unsigned long sys_cpu_us;
} DbWorkerStats;

#endif