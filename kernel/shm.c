#include "shm.h"
#include "mmu.h"
#include "vm.h"
#include "fcntl.h"
#include "memlayout.h"
#include "defs.h"
#include "proc.h"
#include "spinlock.h"

struct shm shmFiz[SHM_MAX];
struct spinlock lock;

void shm_init() {
	initlock(&lock, "shm");
	for (int i = 0;i < SHM_MAX; i++)
	{
		shmFiz[i].refCnt = 0;
		shmFiz[i].size = -1;
		safestrcpy(shmFiz[i].name, "", 0);
	}
}

int shm_open(char *name) {
	acquire(&lock);

	if (strncmp(name, "", 50) == 0 || strlen(name) > 50) {
		release(&lock);
		return -1;
	}

	if (myproc()->procRfc >= SHM_PROC_MAX) {
		release(&lock);
		return -1;
	}



	for (int i = 0;i < SHM_MAX; i++) {
		if (strncmp(name, shmFiz[i].name, 50) == 0) {
			if ((int)myproc()->virtualAddrs[i] != -1) {
				release(&lock);
				return i;
			}
			shmFiz[i].refCnt++;
			myproc()->virtualAddrs[i] = (void*) 0;
			myproc()->procRfc++;
			release(&lock);
			return i;
		}
	}

	for (int i = 0;i < SHM_MAX; i++) {
		if (shmFiz[i].size == -1) {
			safestrcpy(shmFiz[i].name, name, 50);
			shmFiz[i].size = 0;
			shmFiz[i].refCnt++;
			myproc()->virtualAddrs[i] = (void*) 0;
			myproc()->procRfc++;
			release(&lock);
			return i;
		}
	}


	release(&lock);
	return -1;
}

int shm_close(int fd) {
	acquire(&lock);

	if (fd > SHM_MAX || fd < 0) {
		release(&lock);
		return -1;
	}

	if (shmFiz[fd].size == -1) {
		release(&lock);
		return -1;
	}

	if ((int)myproc()->virtualAddrs[fd] == -1) {
		release(&lock);
		return -1;
	}


	int pageCnt = shmFiz[fd].size / PGSIZE;

	if (myproc()->virtualAddrs[fd] > 0) {
		for(int i = 0;i < pageCnt; i++) {
			unmappages(myproc()->pgdir, myproc()->virtualAddrs[fd] + i * PGSIZE);
		}
	}

	myproc()->virtualAddrs[fd] = (void*) -1;
	myproc()->procRfc--;

	if (--shmFiz[fd].refCnt == 0) {
		for (int i = 0;i < pageCnt; i++) {
			kfree(shmFiz[fd].addrMap[i]);
		}
		shmFiz[fd].size = -1;
		safestrcpy(shmFiz[fd].name, "", 50);
	}



	release(&lock);
	return 0;
}

int shm_map(int fd, void **va, int flags) {
	acquire(&lock);


	if ((int)myproc()->virtualAddrs[fd] != 0) {
		release(&lock);
		return -1;
	}


	if (flags != O_RDWR && flags != O_RDONLY) {
		release(&lock);
		return -1;
	}


	if (shmFiz[fd].size <= 0) {
		release(&lock);
		return -1;
	}


	if (fd > SHM_MAX || fd < 0) {
		release(&lock);
		return -1;
	}


	if (flags == O_RDWR) {
		flags = PTE_P | PTE_W | PTE_U;
	}
	else if (flags == O_RDONLY) {
		flags = PTE_P | PTE_U;
	}


	int pageCnt = shmFiz[fd].size / PGSIZE;
	void *objAddr = myproc()->nextAddr;

	for (int i=0;i < pageCnt; i++){
		mappages(myproc()->pgdir, objAddr + i * PGSIZE, PGSIZE, (uint)V2P(shmFiz[fd].addrMap[i]), flags);
	}

	*va = objAddr;
	myproc()->virtualAddrs[fd] = objAddr;
	myproc()->nextAddr += pageCnt * PGSIZE;


	release(&lock);
	return 0;
}

int shm_trunc(int fd, int size) {
	acquire(&lock);


	int maxiSize = SHM_PAGE * PGSIZE;

	if (size > maxiSize || size < 1) {
		release(&lock);
		return -1;
	}


	if (fd >= SHM_MAX || fd < 0) {
		//cprintf("size %d\n", fd);
		release(&lock);
		return -1;
	}



	if(shmFiz[fd].size > 0) {
		release(&lock);
		return -1;
	}



	if ((int)myproc()->virtualAddrs[fd] != 0) {
		release(&lock);
		return -1;
	}


	int pages;
	if (size % PGSIZE == 0) {
		pages = size / PGSIZE;
	}
	else {
		pages = size / PGSIZE + 1;
	}

	for (int i = 0;i < pages; i++) {
		if ((shmFiz[fd].addrMap[i] = kalloc()) == 0) {
			for (int j = i;j >= 0; j--) {
				kfree(shmFiz[fd].addrMap[i]);
			}
			release(&lock);

			return -1;
		}

		memset(shmFiz[fd].addrMap[i], 0, PGSIZE);
	}


	shmFiz[fd].size = pages * PGSIZE;



	//cprintf("size %d\n", shmFiz[fd].size);

	release(&lock);
	return shmFiz[fd].size;
}



