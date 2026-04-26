

Structura Header (comun pentru ambele tipuri)

typedef struct {
    char          magic[4];       /* "IDX1" sau "PRC1"       */
    unsigned int  format_version; /* versiunea formatului: 1  */
    unsigned long snapshot_id;    /* generat cu time(NULL)    */
    unsigned char snapshot_state; /* 0 = OPEN, 1 = SEALED     */
    unsigned int  active_writers; /* instante care scriu acum */
    unsigned int  record_count;   /* numar de inregistrari    */
} DbHeader;



Structura FileRecord (index.db)

Cheie logica: `abs_path` — nu pot exista doua inregistrari cu aceeasi cale.

typedef struct {
    char          abs_path[512];    /* cale absoluta           */
    unsigned long size;             /* bytes, 0 pt non-fisiere */
    long          mtime;            /* Unix timestamp          */
    unsigned int  checksum;         /* CRC-32 al continutului  */
    unsigned long st_dev;           /* device ID din stat      */
    unsigned long st_ino;           /* inode din stat          */
    unsigned char type;             /* 0=fisier 1=dir 2=link 3=fifo */
    char          link_target[256]; /* destinatie symlink      */
} FileRecord;

Symlink-urile sunt inregistrate ca atare, fara dereferentiere (se foloseste `lstat`). Checksum-ul este CRC-32 aplicat pe continutul fisierului, 0 pentru tipurile non-fisier.

Structura ProcRecord (proc.db)

Cheie logica: `pid` — nu pot exista doua inregistrari cu acelasi PID.


typedef struct {
    unsigned int  pid;          /* din /proc/<pid>/stat   */
    unsigned int  ppid;         /* din /proc/<pid>/status */
    char          state;        /* R/S/D/Z/T              */
    char          comm[16];     /* din /proc/<pid>/comm   */
    char          cmdline[256]; /* din /proc/<pid>/cmdline, trunchiat la 255 caractere */
    unsigned long rss;          /* VmRSS din /proc/<pid>/status, in kB */
    unsigned long utime;        /* timp CPU user, in ticks */
    unsigned long stime;        /* timp CPU kernel, in ticks */
} ProcRecord;

Daca un proces dispare in timpul capturii, inregistrarea lui este omisa.

Strategia de actualizare

La fiecare scriere se cauta mai intai daca exista o inregistrare cu aceeasi cheie logica. Daca exista, se suprascrie. Daca nu, se adauga la sfarsit si se incrementeaza `record_count`.

 Sincronizare concurenta

Sincronizarea se face exclusiv cu `fcntl` direct pe fisierul DB, fara fisiere de lock separate. Prima instanta creaza header-ul cu `snapshot_state = OPEN` si `active_writers = 1`. Fiecare instanta ulterioara incrementeaza `active_writers`. La terminare, fiecare instanta decrementeaza `active_writers`, iar ultima care il aduce la 0 seteaza `snapshot_state = SEALED`. Daca o instanta gaseste `snapshot_state = SEALED`, se opreste cu eroare.

Regulile db_diff

Cele doua fisiere trebuie sa aiba acelasi `magic`, acelasi `format_version` si `snapshot_id` diferit, altfel programul se opreste cu eroare.

Pentru index.db compararea se face dupa `abs_path`. O intrare e considerata modificata daca difera cel putin unul dintre: `type`, `size`, `mtime`, `checksum`, `link_target`.

Pentru proc.db compararea se face dupa `pid`. Un proces e considerat modificat semnificativ daca difera `state` sau daca diferenta de `rss` depaseste 1024 kB.


Locatii implicite

- Baza de date fisiere: `data/index.db`
- Baza de date procese: `data/proc.db`
- Raport diff fisiere: `reports/T3_filediff.txt`
- Raport diff procese: `reports/T3_procdiff.txt`

Limite

- Lungime maximă cale absolută: 511 caractere + `\0`
- Lungime maximă destinație symlink: 255 caractere + `\0`
- Lungime maximă nume proces (comm): 15 caractere + `\0`
- Lungime maximă linie comandă (cmdline): 255 caractere + `\0`