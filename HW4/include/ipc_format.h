#ifndef IPC_FORMAT_H
#define IPC_FORMAT_H

#include <semaphore.h>

#define IPC_MAGIC    "IPC4"
#define IPC_VERSION  1
#define DB_MAGIC     "INV4"
#define DB_VERSION   1

#define MAX_WORKERS  16
#define MAX_JOBS     64
#define MAX_RESULTS  32
#define MAX_PATH     512

typedef struct {
    char path[MAX_PATH];
    int  depth;
} Job;


typedef struct {
    char          path[MAX_PATH];
    unsigned long size;
    long          mtime;
    unsigned int  mode;
    unsigned int  uid;
    unsigned int  gid;
    unsigned char sha256[32];
    int           worker_id;
} FileRecord;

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
} WorkerStats;


typedef struct {
    FileRecord buffer[MAX_RESULTS];
    int        head;
    int        tail;
    int        count;
    sem_t      sem_space;  
    sem_t      sem_items;  
    sem_t      sem_lock; 
} ResultChannel;

typedef struct {
    Job   buffer[MAX_JOBS];
    int   head;
    int   tail;
    int   count;
    int   active_jobs;    
    sem_t sem_space;       
    sem_t sem_items;       
    sem_t sem_lock;        
} JobQueue;

typedef struct {
    char  magic[4];
    int   version;
    int   num_workers;
    int   max_depth;
    int   workers_done;
    sem_t sem_workers_done;
} IpcHeader;

typedef struct {
    char magic[4];
    int  format_version;
    int  complete;
    int  file_record_count;
    int  worker_count;
} DbHeader;


#define IPC_SIZE ( sizeof(IpcHeader) + sizeof(JobQueue) + MAX_WORKERS * sizeof(ResultChannel) + MAX_WORKERS * sizeof(WorkerStats) )

#endif