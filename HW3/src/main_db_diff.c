#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/stat.h> 
#include <unistd.h>
#include "../include/db_format.h"
#include "../include/db_utils.h"

void diff_fisiere(int fd_vechi, DbHeader *h_vechi, int fd_nou,   DbHeader *h_nou, FILE *raport)
{
    int i, j;
    FileRecord rec_vechi, rec_nou;

    int aparute   = 0;
    int disparute = 0;
    int modificate = 0;


    for (i = 0; i < h_vechi->record_count; i++) {
        long offset = sizeof(DbHeader) + i * sizeof(FileRecord);
        lseek(fd_vechi, offset, SEEK_SET);
        read(fd_vechi, &rec_vechi, sizeof(FileRecord));


        int gasit = 0;
        for (j = 0; j < h_nou->record_count; j++) {
            offset = sizeof(DbHeader) + j * sizeof(FileRecord);
            lseek(fd_nou, offset, SEEK_SET);
            read(fd_nou, &rec_nou, sizeof(FileRecord));

            if (strncmp(rec_vechi.abs_path, rec_nou.abs_path, MAX_PATH) == 0) {
                gasit = 1;

                int modificat = 0;
                if (rec_vechi.type != rec_nou.type)         modificat = 1;
                if (rec_vechi.size != rec_nou.size)         modificat = 1;
                if (rec_vechi.mtime != rec_nou.mtime)       modificat = 1;
                if (rec_vechi.checksum != rec_nou.checksum) modificat = 1;
                if (strncmp(rec_vechi.link_target,
                            rec_nou.link_target, MAX_LINK) != 0)
                    modificat = 1;

                if (modificat) {
                    fprintf(raport, "[MODIFICAT] %s\n", rec_vechi.abs_path);
                    if (rec_vechi.type != rec_nou.type)
                        fprintf(raport, "  tip:      %d -> %d\n",
                                rec_vechi.type, rec_nou.type);
                    if (rec_vechi.size != rec_nou.size)
                        fprintf(raport, "  size:     %lu -> %lu bytes\n",
                                rec_vechi.size, rec_nou.size);
                    if (rec_vechi.mtime != rec_nou.mtime)
                        fprintf(raport, "  mtime:    %ld -> %ld\n",
                                rec_vechi.mtime, rec_nou.mtime);
                    if (rec_vechi.checksum != rec_nou.checksum)
                        fprintf(raport, "  checksum: %u -> %u\n",
                                rec_vechi.checksum, rec_nou.checksum);
                    if (strncmp(rec_vechi.link_target,
                                rec_nou.link_target, MAX_LINK) != 0)
                        fprintf(raport, "  link:     %s -> %s\n",
                                rec_vechi.link_target, rec_nou.link_target);
                    modificate++;
                }
                break;
            }
        }

        if (!gasit) {
            fprintf(raport, "[DISPARUT]  %s\n", rec_vechi.abs_path);
            disparute++;
        }
    }

    for (i = 0; i < h_nou->record_count; i++) {
        long offset = sizeof(DbHeader) + i * sizeof(FileRecord);
        lseek(fd_nou, offset, SEEK_SET);
        read(fd_nou, &rec_nou, sizeof(FileRecord));

        int gasit = 0;
        for (j = 0; j < h_vechi->record_count; j++) {
            offset = sizeof(DbHeader) + j * sizeof(FileRecord);
            lseek(fd_vechi, offset, SEEK_SET);
            read(fd_vechi, &rec_vechi, sizeof(FileRecord));

            if (strncmp(rec_nou.abs_path, rec_vechi.abs_path, MAX_PATH) == 0) {
                gasit = 1;
                break;
            }
        }

        if (!gasit) {
            fprintf(raport, "[APARUT]    %s\n", rec_nou.abs_path);
            aparute++;
        }
    }

    /* sumar final */
    fprintf(raport, "\n=== SUMAR ===\n");
    fprintf(raport, "Aparute:    %d\n", aparute);
    fprintf(raport, "Disparute:  %d\n", disparute);
    fprintf(raport, "Modificate: %d\n", modificate);
}

void diff_procese(int fd_vechi, DbHeader *h_vechi, int fd_nou,   DbHeader *h_nou, FILE *raport)
{
    int i, j;
    ProcRecord rec_vechi, rec_nou;

    int aparute    = 0;
    int disparute  = 0;
    int modificate = 0;

    unsigned long prag_rss = 1024; 
    for (i = 0; i < h_vechi->record_count; i++) {
        long offset = sizeof(DbHeader) + i * sizeof(ProcRecord);
        lseek(fd_vechi, offset, SEEK_SET);
        read(fd_vechi, &rec_vechi, sizeof(ProcRecord));

        int gasit = 0;
        for (j = 0; j < h_nou->record_count; j++) {
            offset = sizeof(DbHeader) + j * sizeof(ProcRecord);
            lseek(fd_nou, offset, SEEK_SET);
            read(fd_nou, &rec_nou, sizeof(ProcRecord));

            if (rec_vechi.pid == rec_nou.pid) {
                gasit = 1;

                int modificat = 0;
                long diff_rss;

                if (rec_vechi.state != rec_nou.state)
                    modificat = 1;

                diff_rss = (long)rec_nou.rss - (long)rec_vechi.rss;
                if (diff_rss < 0) diff_rss = -diff_rss;
                if (diff_rss > prag_rss)
                    modificat = 1;

                if (modificat) {
                    fprintf(raport, "[MODIFICAT] PID=%u (%s)\n",
                            rec_vechi.pid, rec_vechi.comm);
                    if (rec_vechi.state != rec_nou.state)
                        fprintf(raport, "  state: %c -> %c\n",
                                rec_vechi.state, rec_nou.state);
                    if (diff_rss > prag_rss)
                        fprintf(raport, "  rss:   %lu -> %lu kB\n",
                                rec_vechi.rss, rec_nou.rss);
                    modificate++;
                }
                break;
            }
        }

        if (!gasit) {
            fprintf(raport, "[DISPARUT]  PID=%u (%s)\n",
                    rec_vechi.pid, rec_vechi.comm);
            disparute++;
        }
    }
    for (i = 0; i < h_nou->record_count; i++) {
        long offset = sizeof(DbHeader) + i * sizeof(ProcRecord);
        lseek(fd_nou, offset, SEEK_SET);
        read(fd_nou, &rec_nou, sizeof(ProcRecord));

        int gasit = 0;
        for (j = 0; j < h_vechi->record_count; j++) {
            offset = sizeof(DbHeader) + j * sizeof(ProcRecord);
            lseek(fd_vechi, offset, SEEK_SET);
            read(fd_vechi, &rec_vechi, sizeof(ProcRecord));

            if (rec_nou.pid == rec_vechi.pid) {
                gasit = 1;
                break;
            }
        }

        if (!gasit) {
            fprintf(raport, "[APARUT]    PID=%u (%s)\n",
                    rec_nou.pid, rec_nou.comm);
            aparute++;
        }
    }

    fprintf(raport, "\n=== SUMAR ===\n");
    fprintf(raport, "Aparute:    %d\n", aparute);
    fprintf(raport, "Disparute:  %d\n", disparute);
    fprintf(raport, "Modificate: %d\n", modificate);
}

int main(int argc, char *argv[])
{
    char *path_vechi = NULL;
    char *path_nou   = NULL;
    char *path_out   = NULL;
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--old") == 0 && i + 1 < argc) {
            path_vechi = argv[i + 1];
            i++;
        } else if (strcmp(argv[i], "--new") == 0 && i + 1 < argc) {
            path_nou = argv[i + 1];
            i++;
        } else if (strcmp(argv[i], "--out") == 0 && i + 1 < argc) {
            path_out = argv[i + 1];
            i++;
        }
    }

    if (path_vechi == NULL || path_nou == NULL || path_out == NULL) {
        fprintf(stderr, "Utilizare: db_diff --old <db1> --new <db2> --out <raport>\n");
        return 1;
    }

    int fd_vechi = db_open(path_vechi);
    int fd_nou   = db_open(path_nou);
    if (fd_vechi == -1 || fd_nou == -1)
        return 1;

    DbHeader h_vechi, h_nou;
    if (db_read_header(fd_vechi, &h_vechi) == -1 ||
        db_read_header(fd_nou,   &h_nou)   == -1)
        return 1;

    if (strncmp(h_vechi.magic, h_nou.magic, 4) != 0) {
        fprintf(stderr, "Eroare: fisierele nu sunt de acelasi tip\n");
        return 1;
    }

    if (h_vechi.format_version != h_nou.format_version) {
        fprintf(stderr, "Eroare: versiuni de format diferite\n");
        return 1;
    }
    if (h_vechi.snapshot_id == h_nou.snapshot_id) {
        fprintf(stderr, "Eroare: cele doua fisiere au acelasi snapshot_id\n");
        return 1;
    }

    mkdir("reports", 0755);
    FILE *raport = fopen(path_out, "w");
    if (raport == NULL) {
        perror("fopen raport");
        return 1;
    }

    if (strncmp(h_vechi.magic, MAGIC_IDX, 4) == 0) {
        fprintf(raport, "=== DIFF FISIERE ===\n");
        fprintf(raport, "Vechi: %s (snapshot_id=%lu, %u inregistrari)\n",
                path_vechi, h_vechi.snapshot_id, h_vechi.record_count);
        fprintf(raport, "Nou:   %s (snapshot_id=%lu, %u inregistrari)\n\n",
                path_nou, h_nou.snapshot_id, h_nou.record_count);
        diff_fisiere(fd_vechi, &h_vechi, fd_nou, &h_nou, raport);

    } else if (strncmp(h_vechi.magic, MAGIC_PROC, 4) == 0) {
        fprintf(raport, "=== DIFF PROCESE ===\n");
        fprintf(raport, "Vechi: %s (snapshot_id=%lu, %u inregistrari)\n",
                path_vechi, h_vechi.snapshot_id, h_vechi.record_count);
        fprintf(raport, "Nou:   %s (snapshot_id=%lu, %u inregistrari)\n\n",
                path_nou, h_nou.snapshot_id, h_nou.record_count);
        diff_procese(fd_vechi, &h_vechi, fd_nou, &h_nou, raport);

    } else {
        fprintf(stderr, "Eroare: tip de baza de date necunoscut\n");
        fclose(raport);
        return 1;
    }

    fclose(raport);
    close(fd_vechi);
    close(fd_nou);
    printf("Raport generat: %s\n", path_out);
    return 0;
}