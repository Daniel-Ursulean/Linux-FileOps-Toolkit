#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/resource.h>
#include <time.h>
#include <openssl/sha.h>
#include "../include/ipc_format.h"

void proceseaza_job(Job job, IpcHeader *header, JobQueue *jobs,ResultChannel *canal, WorkerStats *stats, int max_depth);
void calculeaza_sha256(const char *path, unsigned char *hash);

int main(int argc, char *argv[])
{
    int   worker_id = -1;
    char *ipc_path  = NULL;
    for (int i = 1; i < argc; i++) 
    {
        if (strcmp(argv[i], "--worker-id") == 0 && i + 1 < argc)
            worker_id = atoi(argv[++i]);
        else if (strcmp(argv[i], "--ipc") == 0 && i + 1 < argc)
            ipc_path = argv[++i];
    }

    if (worker_id == -1 || ipc_path == NULL) 
    {
        fprintf(stderr, "Model de folosire: fileops_worker --worker-id <id> --ipc <path>\n");
        return 1;
    }

    int fd = open(ipc_path, O_RDWR);
    if (fd == -1) { perror("open ipc"); return 1; }

    void *ipc_mem = mmap(NULL, IPC_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (ipc_mem == MAP_FAILED) { perror("mmap"); return 1; }
    close(fd);
    IpcHeader *header = (IpcHeader *) ipc_mem;
    JobQueue *jobs = (JobQueue *) (ipc_mem + sizeof(IpcHeader));
    ResultChannel *channels = (ResultChannel *)(ipc_mem + sizeof(IpcHeader) + sizeof(JobQueue));
    WorkerStats *stats = (WorkerStats *) (ipc_mem + sizeof(IpcHeader) + sizeof(JobQueue) + MAX_WORKERS * sizeof(ResultChannel));
    ResultChannel *canal = &channels[worker_id];
    WorkerStats *stats_proprii = &stats[worker_id];
\
    memset(stats_proprii, 0, sizeof(WorkerStats));
    stats_proprii->worker_id = worker_id;
    stats_proprii->pid= getpid();

    struct timeval start, end;
    gettimeofday(&start, NULL);
    while (1) 
    {
        if (sem_trywait(&jobs->sem_items) == -1) 
        {
            sem_wait(&jobs->sem_lock);
            int active = jobs->active_jobs;
            int count  = jobs->count;
            sem_post(&jobs->sem_lock);
            if (active == 0 && count == 0)
                break; 
            usleep(1000);
            continue;
        }
        sem_wait(&jobs->sem_lock);
        Job job = jobs->buffer[jobs->head];
        jobs->head = (jobs->head + 1) % MAX_JOBS;
        jobs->count--;
        jobs->active_jobs++;
        sem_post(&jobs->sem_lock);
        sem_post(&jobs->sem_space);

        proceseaza_job(job, header, jobs, canal, stats_proprii, header->max_depth);
        sem_wait(&jobs->sem_lock);
        jobs->active_jobs--;
        sem_post(&jobs->sem_lock);

        stats_proprii->jobs_processed++;
    }

    gettimeofday(&end, NULL);
    stats_proprii->wall_time_ms =(end.tv_sec- start.tv_sec)  * 1000 +(end.tv_usec - start.tv_usec) / 1000;

    struct rusage usage;
    getrusage(RUSAGE_SELF, &usage);
    stats_proprii->user_cpu_us = usage.ru_utime.tv_sec * 1000000+ usage.ru_utime.tv_usec;
    stats_proprii->sys_cpu_us  = usage.ru_stime.tv_sec * 1000000 + usage.ru_stime.tv_usec;

    sem_wait(&header->sem_workers_done);
    header->workers_done++;
    sem_post(&header->sem_workers_done);

    munmap(ipc_mem, IPC_SIZE);
    return 0;
}