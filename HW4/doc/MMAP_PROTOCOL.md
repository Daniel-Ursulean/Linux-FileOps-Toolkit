## Layout fișier IPC

Fișierul IPC este mapat în memorie cu `mmap(..., MAP_SHARED, ...)` și este
accesibil simultan de manager și toți workerii. Este organizat astfel:

[ IpcHeader ]
[ JobQueue ]
[ ResultChannel x MAX_WORKERS (16) ]
[ WorkerStats x MAX_WORKERS (16) ]

Dimensiunea totală este fixă și calculată la compilare prin constanta `IPC_SIZE`.

## IpcHeader

Conține configurația rulării și contorul de workeri terminați.
`workers_done` este protejat de `sem_workers_done`.

## JobQueue

Buffer circular de capacitate `MAX_JOBS = 64`. Conține directoare de scanat.
Managerul pune primul job (`--root`). Workerii scot job-uri și pun job-uri noi
pentru subdirectoarele descoperite.

Sincronizare:
- `sem_space` — inițializat cu `MAX_JOBS`, decrementat la scriere
- `sem_items` — inițializat cu `0`, incrementat la scriere
- `sem_lock`  — mutex, inițializat cu `1`

## ResultChannel

Fiecare worker are propriul canal, buffer circular de capacitate
`MAX_RESULTS = 32`. Workerul pune `FileRecord`-uri în el, managerul le scoate.

Sincronizare identică cu `JobQueue`. Dacă canalul e plin, workerul
blochează pe `sem_space` până managerul consumă un record (backpressure).

## WorkerStats

Fiecare worker își scrie statisticile în zona proprie. Managerul le citește
după `waitpid()`.

## Condiția de terminare

Fiecare worker verifică `count == 0 && active_jobs == 0` sub `sem_lock`
înainte să se termine. Ultimul worker care termină face
`workers_done == num_workers`, semnal pentru manager că poate scrie DB-ul.

## Sincronizare

Toate structurile partajate sunt protejate prin semafoare POSIX anonime
(`sem_init` cu `pshared=1`) plasate direct în zona mmap. Nu se folosesc
fișiere de lock separate.