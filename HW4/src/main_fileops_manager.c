#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <stdlib.h>
#include <time.h>
#include "../include/ipc_format.h"

void init_ipc(IpcHeader *header, int num_workers, int max_depth)
{
    strncpy(header->magic, IPC_MAGIC, 4);
    header->version= IPC_VERSION;
    header->num_workers = num_workers;
    header->max_depth = max_depth;
    header->workers_done = 0;
    sem_init(&header->sem_workers_done, 1, 1);

    JobQueue *jobs = (JobQueue *)((void *)header + sizeof(IpcHeader));
    jobs->head = 0;
    jobs->tail= 0;
    jobs->count = 0;
    jobs->active_jobs =0;
    sem_init(&jobs->sem_space, 1, MAX_JOBS);
    sem_init(&jobs->sem_items, 1, 0);
    sem_init(&jobs->sem_lock, 1, 1);

    ResultChannel *channels = (ResultChannel *) ((void *)jobs + sizeof(JobQueue));
    int i;
    for (i = 0; i < MAX_WORKERS; i++) 
    {
        channels[i].head = 0;
        channels[i].tail= 0;
        channels[i].count =0;
        sem_init(&channels[i].sem_space, 1,MAX_RESULTS);
        sem_init(&channels[i].sem_items,1, 0);
        sem_init(&channels[i].sem_lock,1, 1);
    }
    WorkerStats *stats = (WorkerStats *)((void *)channels + MAX_WORKERS * sizeof(ResultChannel));
    memset(stats, 0, MAX_WORKERS * sizeof(WorkerStats));
}

void porneste_workeri(int num_workers, char *ipc_path, pid_t *pids)
{
    int i;
    for (i = 0; i < num_workers; i++) 
    {
        pid_t pid = fork();
        if (pid == 0) {
            char id_str[16];
            snprintf(id_str, sizeof(id_str), "%d", i);
            execl("bin/fileops_worker", "fileops_worker","--worker-id", id_str, "--ipc", ipc_path, NULL);
            perror("execl");
            exit(1);
        } 
        else if (pid > 0) {
            pids[i] = pid;
            //printf("Worker %d pornit cu PID %d\n", i, pid);
        } 
        else {
            perror("fork");
            exit(1);
        }
    }
}

void colecteaza_rezultate(IpcHeader *header, JobQueue *jobs,ResultChannel *channels, int num_workers,FileRecord *records, int *total)
{
    *total = 0;
    while (1) 
    {
        int i;
        int ceva_de_facut = 0;

        for (i = 0; i < num_workers; i++) 
        {

            sem_wait(&channels[i].sem_lock);
            int count = channels[i].count;
            sem_post(&channels[i].sem_lock);

            if (count > 0) 
            {
                ceva_de_facut = 1;

                sem_wait(&channels[i].sem_items);
                sem_wait(&channels[i].sem_lock);

                records[*total] = channels[i].buffer[channels[i].head];
                channels[i].head = (channels[i].head + 1) % MAX_RESULTS;
                channels[i].count--;
                (*total)++;

                sem_post(&channels[i].sem_lock);
                sem_post(&channels[i].sem_space);
            }
        }

        sem_wait(&header->sem_workers_done);
        int done = header->workers_done;
        sem_post(&header->sem_workers_done);

        if (done == num_workers && !ceva_de_facut)
            break;
    }

    printf("Manager a colectat %d fisiere\n", *total);
}
void scrie_db(char *db_path, FileRecord *records, int total, WorkerStats *stats, int num_workers)
{
    char tmp_path[MAX_PATH];
    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", db_path);

    int fd = open(tmp_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd == -1) { perror("open db tmp"); return; }

    DbHeader h;
    strncpy(h.magic, DB_MAGIC, 4);
    h.format_version    = DB_VERSION;
    h.complete          = 0;  /* inca nu e gata */
    h.file_record_count = total;
    h.worker_count      = num_workers;
    write(fd, &h, sizeof(DbHeader));

    int i;
    for (i = 0; i < total; i++)
        write(fd, &records[i], sizeof(FileRecord));

    for (i = 0; i < num_workers; i++)
        write(fd, &stats[i], sizeof(WorkerStats));

    h.complete = 1;
    lseek(fd, 0, SEEK_SET);
    write(fd, &h, sizeof(DbHeader));

    close(fd);

    rename(tmp_path, db_path);
    printf("DB scris: %s (%d fisiere, %d workeri)\n", db_path, total, num_workers);
}
void verify_db(char *db_path)
{
    int fd = open(db_path, O_RDONLY);
    if (fd == -1) {
        fprintf(stderr, "Eroare: nu pot deschide %s\n", db_path);
        exit(1);
    }

    DbHeader h;
    read(fd, &h, sizeof(DbHeader));

    if (strncmp(h.magic, DB_MAGIC, 4) != 0) {
        fprintf(stderr, "Eroare: magic invalid\n");
        close(fd); exit(1);
    }
    if (h.format_version != DB_VERSION) {
        fprintf(stderr, "Eroare: versiune invalida\n");
        close(fd); exit(1);
    }

    long asteptat = sizeof(DbHeader) + h.file_record_count * sizeof(FileRecord)+ h.worker_count* sizeof(WorkerStats);
    long actual = lseek(fd, 0, SEEK_END);

    if (actual != asteptat) 
    {
        fprintf(stderr, "Eroare: Dimensiune incorecta (%ld vs %ld)\n",actual, asteptat);
        close(fd); exit(1);
    }

    close(fd);
    printf("DB valid\n");
    exit(0);
    
}

void dump_db(char *db_path)
{
    int fd = open(db_path, O_RDONLY);
    if (fd == -1) {
        fprintf(stderr, "Eroare: nu pot deschide %s\n", db_path);
        exit(1);
    }

    DbHeader h;
    read(fd, &h, sizeof(DbHeader));
    close(fd);

    printf("magic=%.*s\n",4, h.magic);
    printf("version=%d\n",h.format_version);
    printf("complete=%d\n",h.complete);
    printf("file_record_count=%d\n",h.file_record_count);
    printf("worker_count=%d\n", h.worker_count);
}




int main(int argc, char *argv[])
{
    char *root       = NULL;
    char *ipc_path   = "data/ipc.mmap";
    char *db_path    = "data/inventory.db";
    int   num_workers = 0;
    int   max_depth   = -1;   /* -1 = fara limita */
    int   do_verify   = 0;
    int   do_dump     = 0;
    int i;

    for (i = 1; i < argc; i++) 
    {
        if (strcmp(argv[i], "--root") == 0 && i + 1 < argc)
            root = argv[++i];
        else if (strcmp(argv[i], "--workers") == 0 && i + 1 < argc)
            num_workers = atoi(argv[++i]);
        else if (strcmp(argv[i], "--ipc") == 0 && i + 1 < argc)
            ipc_path = argv[++i];
        else if (strcmp(argv[i], "--db") == 0 && i + 1 < argc)
            db_path = argv[++i];
        else if (strcmp(argv[i], "--max-depth") == 0 && i + 1 < argc)
            max_depth = atoi(argv[++i]);
        else if (strcmp(argv[i], "--verify") == 0)
            do_verify = 1;
        else if (strcmp(argv[i], "--dump") == 0)
            do_dump = 1;
    }

    if (do_verify) { verify_db(db_path); return 0; }
    if (do_dump)   { dump_db(db_path);   return 0; }

    if (root == NULL) 
    {
        fprintf(stderr, "Eroare: --root este obligatoriu\n");
        return 1;
    }
    if (num_workers < 1) 
    {
        fprintf(stderr, "Eroare: --workers trebuie sa fie cel putin 1\n");
        return 1;
    }

    struct stat st;
    if (stat(root, &st) == -1 || !S_ISDIR(st.st_mode)) 
    {
        fprintf(stderr, "Eroare: --root nu este un director valid\n");
        return 1;
    }

    mkdir("data", 0755);
    int fd_ipc = open(ipc_path, O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd_ipc == -1) { perror("open ipc"); return 1; }

    ftruncate(fd_ipc, IPC_SIZE);

    void *ipc_mem = mmap(NULL, IPC_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd_ipc, 0);
    if (ipc_mem == MAP_FAILED) { perror("mmap"); return 1; }
    close(fd_ipc); 

    IpcHeader *header = (IpcHeader *) ipc_mem;
    JobQueue *jobs = (JobQueue *) (ipc_mem + sizeof(IpcHeader));
    ResultChannel *channels = (ResultChannel *)(ipc_mem + sizeof(IpcHeader) + sizeof(JobQueue));
    WorkerStats *stats = (WorkerStats *) (ipc_mem + sizeof(IpcHeader) + sizeof(JobQueue) + MAX_WORKERS * sizeof(ResultChannel));

    init_ipc(header, num_workers, max_depth);

    strncpy(jobs->buffer[0].path,root, MAX_PATH - 1);
    jobs->buffer[0].depth = 0;
    jobs->tail= 1;
    jobs->count = 1;
    jobs->active_jobs = 0;
    sem_post(&jobs->sem_items);

    pid_t pids[MAX_WORKERS];
    porneste_workeri(num_workers, ipc_path, pids);

    FileRecord records[10000];
    int total = 0;
    colecteaza_rezultate(header, jobs, channels, num_workers,records, &total);

    for (i = 0; i < num_workers; i++) 
    {
        int status;
        waitpid(pids[i], &status, 0);
        stats[i].exit_status = WEXITSTATUS(status);
        printf("Worker %d (PID %d) terminat cu exit code %d\n", i, pids[i], stats[i].exit_status);
    }

    scrie_db(db_path, records, total, stats, num_workers);
    munmap(ipc_mem, IPC_SIZE);
    return 0;
}