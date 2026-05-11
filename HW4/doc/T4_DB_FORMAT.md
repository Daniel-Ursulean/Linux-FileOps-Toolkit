## Layout

[ DbHeader ]
[ FileRecord x file_record_count ]
[ WorkerStats x worker_count ]

## DbHeader

```c
typedef struct {
    char magic[4];          /* "INV4"                      */
    int  format_version;    /* versiunea formatului: 1      */
    int  complete;          /* 0 = in lucru, 1 = terminat  */
    int  file_record_count; /* numarul de fisiere gasite    */
    int  worker_count;      /* numarul de workeri folositi  */
} DbHeader;
```

## FileRecord

```c
typedef struct {
    char          path[512];  /* calea absoluta             */
    unsigned long size;       /* dimensiunea in bytes        */
    long          mtime;      /* data modificarii            */
    unsigned int  mode;       /* permisiunile                */
    unsigned int  uid;        /* user ID                     */
    unsigned int  gid;        /* group ID                    */
    unsigned char sha256[32]; /* hash SHA256 al continutului */
} FileRecord;


Doar fișierele regulate sunt stocate. Symlink-urile sunt ignorate.

## WorkerStats

```c
typedef struct {
    int           worker_id;
    int           pid;
    int           exit_status;
    int           jobs_processed;   /* directoare scanate   */
    int           files_emitted;    /* fisiere gasite        */
    unsigned long bytes_emitted;    /* bytes totali          */
    unsigned long wall_time_ms;     /* timp total in ms      */
    unsigned long user_cpu_us;      /* timp CPU user in us   */
    unsigned long sys_cpu_us;       /* timp CPU kernel in us */
} WorkerStats;
```

`user_cpu_us` și `sys_cpu_us` sunt colectate de worker cu `getrusage(RUSAGE_SELF)`
înainte de terminare și scrise în zona IPC. Managerul le citește după `waitpid()`.

## Limite

- Lungime maximă cale: 511 caractere + `\0`
- Hash SHA256: 32 bytes, calculat cu OpenSSL

## Scriere atomică

DB-ul este scris într-un fișier temporar `<db_path>.tmp` și publicat
prin `rename()`. Câmpul `complete` este inițializat cu `0` și setat
la `1` doar după scrierea tuturor înregistrărilor.

## Condiții de validitate

Un DB este valid dacă:
- `magic` este `INV4`
- `format_version` este `1`
- dimensiunea fișierului este egală cu `sizeof(DbHeader) + file_record_count * sizeof(FileRecord) + worker_count * sizeof(WorkerStats)`