#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <time.h>
#include "../include/db_format.h"
#include "../include/db_utils.h"

int gestioneaza_header(int fd)
{
    DbHeader h;

    db_lock(fd, 0, sizeof(DbHeader));

    long dimensiune = lseek(fd, 0, SEEK_END);

    if (dimensiune == 0) {
        memset(&h, 0, sizeof(DbHeader));
        strncpy(h.magic, MAGIC_IDX, 4);
        h.format_version = FORMAT_VERSION;
        h.snapshot_id = (unsigned long) time(NULL) ^ ((unsigned long) getpid() << 16);
        h.snapshot_state = SNAPSHOT_OPEN;
        h.active_writers = 1;
        h.record_count   = 0;

        db_write_header(fd, &h);
        printf("Snapshot nou creat, ID: %lu\n", h.snapshot_id);

    } else {
        db_read_header(fd, &h);

        if (!db_header_valid(&h, MAGIC_IDX)) {
            fprintf(stderr, "Eroare: fisier DB invalid sau corupt\n");
            db_unlock(fd, 0, sizeof(DbHeader));
            return -1;
        }

        if (h.snapshot_state == SNAPSHOT_SEALED) {
            fprintf(stderr, "Eroare: snapshot-ul este SEALED, nu se mai pot adauga date\n");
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

void scrie_inregistrare(int fd, const char *cale, struct stat *st)
{
    FileRecord rec;
    memset(&rec, 0, sizeof(FileRecord));

    strncpy(rec.abs_path, cale, MAX_PATH - 1);
    rec.mtime  = st->st_mtime;
    rec.st_dev = st->st_dev;
    rec.st_ino = st->st_ino;

    if (S_ISREG(st->st_mode)) {
        rec.type     = 0; 
        rec.size     = st->st_size;
        rec.checksum = db_crc32(cale);

    } else if (S_ISDIR(st->st_mode)) {
        rec.type = 1; 
        rec.size = 0;

    } else if (S_ISLNK(st->st_mode)) {
        rec.type = 2; 
        rec.size = 0;
        readlink(cale, rec.link_target, MAX_LINK - 1);

    } else if (S_ISFIFO(st->st_mode)) {
        rec.type = 3; 
        rec.size = 0;
    }


    db_lock(fd, 0, sizeof(DbHeader));

    DbHeader h;
    db_read_header(fd, &h);


    int gasit = -1;
    int i;
    for (i = 0; i < h.record_count; i++) {
        FileRecord existent;
        long offset = sizeof(DbHeader) + i * sizeof(FileRecord);
        lseek(fd, offset, SEEK_SET);
        read(fd, &existent, sizeof(FileRecord));

        if (strncmp(existent.abs_path, cale, MAX_PATH) == 0) {
            gasit = i;
            break;
        }
    }

    if (gasit == -1) {
        long offset = sizeof(DbHeader) + h.record_count * sizeof(FileRecord);
        lseek(fd, offset, SEEK_SET);
        write(fd, &rec, sizeof(FileRecord));
        h.record_count++;
        db_write_header(fd, &h);
    } else {
        long offset = sizeof(DbHeader) + gasit * sizeof(FileRecord);
        lseek(fd, offset, SEEK_SET);
        write(fd, &rec, sizeof(FileRecord));
    }

    db_unlock(fd, 0, sizeof(DbHeader));
}

void parcurge_director(int fd, const char *cale)
{
    DIR *dir = opendir(cale);
    if (dir == NULL) {
        perror(cale);
        return;
    }

    struct dirent *intrare;

    while ((intrare = readdir(dir)) != NULL) {

        if (strcmp(intrare->d_name, ".") == 0 ||
            strcmp(intrare->d_name, "..") == 0)
            continue;

        char cale_completa[MAX_PATH];
        snprintf(cale_completa, sizeof(cale_completa),
                 "%s/%s", cale, intrare->d_name);

        struct stat st;
        if (lstat(cale_completa, &st) == -1) {
            perror(cale_completa);
            continue;
        }

        scrie_inregistrare(fd, cale_completa, &st);

        if (S_ISDIR(st.st_mode))
            parcurge_director(fd, cale_completa);
    }

    closedir(dir);
}

void finalizeaza(int fd)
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
    char *root = NULL;
    char *db_path = "data/index.db";
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--root") == 0 && i + 1 < argc) {
            root = argv[i + 1];
            i++;
        } else if (strcmp(argv[i], "--db") == 0 && i + 1 < argc) {
            db_path = argv[i + 1];
            i++;
        }
    }

    if (root == NULL) {
        fprintf(stderr, "Eroare: --root este obligatoriu\n");
        return 1;
    }

    mkdir("data", 0755);

    int fd = db_open(db_path);
    if (fd == -1)
        return 1;

    if (gestioneaza_header(fd) == -1) {
        close(fd);
        return 1;
    }

    parcurge_director(fd, root);

    finalizeaza(fd);

    close(fd);
    return 0;
}

