#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <time.h>
#include <ctype.h>
#include "../include/db_format.h"
#include "../include/db_utils.h"

int gestioneaza_header_proc(int fd)
{
    DbHeader h;

    db_lock(fd, 0, sizeof(DbHeader));

    long dimensiune = lseek(fd, 0, SEEK_END);

    if (dimensiune == 0) {
        memset(&h, 0, sizeof(DbHeader));
        strncpy(h.magic, MAGIC_PROC, 4);
        h.format_version = FORMAT_VERSION;
        h.snapshot_id = (unsigned long) time(NULL) ^ ((unsigned long) getpid() << 16);
        h.snapshot_state = SNAPSHOT_OPEN;
        h.active_writers = 1;
        h.record_count   = 0;

        db_write_header(fd, &h);
        printf("Snapshot nou creat, ID: %lu\n", h.snapshot_id);

    } else {
        db_read_header(fd, &h);

        if (!db_header_valid(&h, MAGIC_PROC)) {
            fprintf(stderr, "Eroare: fisier DB invalid sau corupt\n");
            db_unlock(fd, 0, sizeof(DbHeader));
            return -1;
        }

        if (h.snapshot_state == SNAPSHOT_SEALED) {
            fprintf(stderr, "Eroare: snapshot-ul este SEALED\n");
            db_unlock(fd, 0, sizeof(DbHeader));
            return -1;
        }

        h.active_writers++;
        db_write_header(fd, &h);
        printf("Atasat la snapshot existent, ID: %lu, writers: %u\n",
               h.snapshot_id, h.active_writers);
    }

    db_unlock(fd, 0, sizeof(DbHeader));
    return 0;
}



void scrie_proc_record(int fd, unsigned int pid)
{
    ProcRecord rec;
    memset(&rec, 0, sizeof(ProcRecord));
    rec.pid = pid;

    char cale[256];
    char buffer[512];
    FILE *f;

    snprintf(cale, sizeof(cale), "/proc/%u/comm", pid);
    f = fopen(cale, "r");
    if (f == NULL)
        return; 
    fgets(rec.comm, sizeof(rec.comm), f);
    fclose(f);
    int len = strlen(rec.comm);
    if (len > 0 && rec.comm[len - 1] == '\n')
        rec.comm[len - 1] = '\0';

    snprintf(cale, sizeof(cale), "/proc/%u/cmdline", pid);
    f = fopen(cale, "r");
    if (f != NULL) {
        int cititi = fread(rec.cmdline, 1, MAX_CMDLINE - 1, f);
        fclose(f);
        int k;
        for (k = 0; k < cititi - 1; k++)
            if (rec.cmdline[k] == '\0')
                rec.cmdline[k] = ' ';
    }

    snprintf(cale, sizeof(cale), "/proc/%u/status", pid);
    f = fopen(cale, "r");
    if (f == NULL)
        return; 

    while (fgets(buffer, sizeof(buffer), f) != NULL) {
        if (strncmp(buffer, "PPid:", 5) == 0)
            sscanf(buffer, "PPid: %u", &rec.ppid);
        else if (strncmp(buffer, "State:", 6) == 0)
            sscanf(buffer, "State: %c", &rec.state);
        else if (strncmp(buffer, "VmRSS:", 6) == 0)
            sscanf(buffer, "VmRSS: %lu", &rec.rss);
    }
    fclose(f);

    
    snprintf(cale, sizeof(cale), "/proc/%u/stat", pid);
    f = fopen(cale, "r");
    if (f != NULL) {
        
        unsigned long utime, stime;
        sscanf(buffer,
            "%*d %*s %*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %lu %lu",
            &utime, &stime);
        fgets(buffer, sizeof(buffer), f);
        fclose(f);
        sscanf(buffer,
            "%*d %*s %*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %lu %lu",
            &rec.utime, &rec.stime);
    }

    db_lock(fd, 0, sizeof(DbHeader));

    DbHeader h;
    db_read_header(fd, &h);

    int gasit = -1;
    int i;
    for (i = 0; i < h.record_count; i++) {
        ProcRecord existent;
        long offset = sizeof(DbHeader) + i * sizeof(ProcRecord);
        lseek(fd, offset, SEEK_SET);
        read(fd, &existent, sizeof(ProcRecord));

        if (existent.pid == pid) {
            gasit = i;
            break;
        }
    }

    if (gasit == -1) {
        long offset = sizeof(DbHeader) + h.record_count * sizeof(ProcRecord);
        lseek(fd, offset, SEEK_SET);
        write(fd, &rec, sizeof(ProcRecord));
        h.record_count++;
        db_write_header(fd, &h);
    } else {
        long offset = sizeof(DbHeader) + gasit * sizeof(ProcRecord);
        lseek(fd, offset, SEEK_SET);
        write(fd, &rec, sizeof(ProcRecord));
    }

    db_unlock(fd, 0, sizeof(DbHeader));
}

void finalizeaza_proc(int fd)
{
    db_lock(fd, 0, sizeof(DbHeader));

    DbHeader h;
    db_read_header(fd, &h);

    h.active_writers--;

    if (h.active_writers == 0) {
        h.snapshot_state = SNAPSHOT_SEALED;
        printf("Snapshot sigilat.\n");
    }

    db_write_header(fd, &h);
    db_unlock(fd, 0, sizeof(DbHeader));
}



int main(int argc, char *argv[])
{
    char *db_path = "data/proc.db";
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--db") == 0 && i + 1 < argc) {
            db_path = argv[i + 1];
            i++;
        }
    }

    mkdir("data", 0755);

    int fd = db_open(db_path);
    if (fd == -1)
        return 1;

    if (gestioneaza_header_proc(fd) == -1) {
        close(fd);
        return 1;
    }

    DIR *proc_dir = opendir("/proc");
    if (proc_dir == NULL) {
        perror("opendir /proc");
        close(fd);
        return 1;
    }

    struct dirent *intrare;
    while ((intrare = readdir(proc_dir)) != NULL) {

        int e_pid = 1;
        int j;
        for (j = 0; intrare->d_name[j] != '\0'; j++) {
            if (!isdigit(intrare->d_name[j])) {
                e_pid = 0;
                break;
            }
        }
        if (!e_pid)
            continue;

        unsigned int pid = (unsigned int) atoi(intrare->d_name);
        scrie_proc_record(fd, pid);
    }

    closedir(proc_dir);
    finalizeaza_proc(fd);
    close(fd);
    return 0;
}