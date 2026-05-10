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

void calculeaza_sha256(const char *path, unsigned char *hash)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        memset(hash, 0, 32);
        return;
    }

    SHA256_CTX ctx;
    SHA256_Init(&ctx);

    unsigned char buffer[4096];
    int cititi;
    while ((cititi = fread(buffer, 1, sizeof(buffer), f)) > 0)
        SHA256_Update(&ctx, buffer, cititi);
    SHA256_Final(hash, &ctx);
    fclose(f);
}

void proceseaza_job(Job job, IpcHeader *header, JobQueue *jobs,ResultChannel *canal, WorkerStats *stats, int max_depth)
{
    DIR *dir = opendir(job.path);
    if (dir == NULL) {
        perror(job.path);
        return;
    }

    struct dirent *intrare;
    while ((intrare = readdir(dir)) != NULL) {

        if (strcmp(intrare->d_name, ".") == 0 || strcmp(intrare->d_name, "..") == 0)
            continue;

        char cale[MAX_PATH];
        snprintf(cale, sizeof(cale), "%s/%s", job.path, intrare->d_name);

        struct stat st;
        if (lstat(cale, &st) == -1) 
        {
            perror(cale);
            continue;
        }
        if (S_ISLNK(st.st_mode)) {
            continue;
        } else if (S_ISDIR(st.st_mode)) {
            if (max_depth != -1 && job.depth + 1 > max_depth)
                continue;

            Job job_nou;
            strncpy(job_nou.path, cale, MAX_PATH - 1);
            job_nou.depth = job.depth + 1;

            sem_wait(&jobs->sem_space);
            sem_wait(&jobs->sem_lock);
            jobs->buffer[jobs->tail] = job_nou;
            jobs->tail = (jobs->tail + 1) % MAX_JOBS;
            jobs->count++;
            sem_post(&jobs->sem_lock);
            sem_post(&jobs->sem_items);

        } else if (S_ISREG(st.st_mode)) 
        {
            FileRecord rec;
            memset(&rec, 0, sizeof(FileRecord));
            strncpy(rec.path, cale, MAX_PATH - 1);
            rec.size  = st.st_size;
            rec.mtime = st.st_mtime;
            rec.mode  = st.st_mode;
            rec.uid   = st.st_uid;
            rec.gid   = st.st_gid;
            calculeaza_sha256(cale, rec.sha256);

            sem_wait(&canal->sem_space);
            sem_wait(&canal->sem_lock);
            canal->buffer[canal->tail] = rec;
            canal->tail = (canal->tail + 1) % MAX_RESULTS;
            canal->count++;
            sem_post(&canal->sem_lock);
            sem_post(&canal->sem_items);

            stats->files_emitted++;
            stats->bytes_emitted += st.st_size;
        }
    }

    closedir(dir);
}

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
    
        sem_wait(&jobs->sem_lock);
        int count  = jobs->count;
        int active = jobs->active_jobs;
        sem_post(&jobs->sem_lock);

        if (count == 0 && active == 0) {
            break;
        }

        if (count == 0) {
            usleep(1000);
            continue;
        }

        sem_wait(&jobs->sem_items);
        sem_wait(&jobs->sem_lock);
        Job job = jobs->buffer[jobs->head];
        jobs->head = (jobs->head + 1) % MAX_JOBS;
        jobs->count--;
        jobs->active_jobs++;
        sem_post(&jobs->sem_lock);
        sem_post(&jobs->sem_space);

        proceseaza_job(job, header, jobs, canal, stats, header->max_depth);

        /* marcam job-ul ca terminat */
        sem_wait(&jobs->sem_lock);
        jobs->active_jobs--;
        sem_post(&jobs->sem_lock);

        stats->jobs_processed++;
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