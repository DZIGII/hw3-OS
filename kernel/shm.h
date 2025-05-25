#ifndef SHM_H
#define SHM_H

#define SHM_MAX 64
#define SHM_PAGE 32
#define SHM_PROC_MAX 16

void print_shm(int id);

struct shm {
	int size;
	char name[50];
	int refCnt;
	void *addrMap[SHM_PAGE];
};

extern struct shm shmFiz[SHM_MAX];

void shm_init(void);
int shm_open(char *name);
int shm_close(int fd);
int shm_map(int fd, void **va, int flags);
int shm_trunc(int fd, int size);

#endif//SHM_H
