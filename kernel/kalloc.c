// Physical memory allocator, for user processes,
// kernel stacks, page-table pages,
// and pipe buffers. Allocates whole 4096-byte pages.

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "riscv.h"
#include "defs.h"

void freerange(void *pa_start, void *pa_end);

extern char end[]; // first address after kernel.
                   // defined by kernel.ld.

struct run {
  struct run *next;
};

struct {
  struct spinlock locks[NCPU];
  char lock_names[NCPU][8];
  struct run *freelists[NCPU];
} kmem;

void
kinit()
{
  for (int i = 0; i < NCPU; ++i) {
    snprintf(kmem.lock_names[i], sizeof(kmem.lock_names[i]), "kmem %d", i);
    initlock(&kmem.locks[i], kmem.lock_names[i]);
  }
  freerange(end, (void*)PHYSTOP);
}

void
freerange(void *pa_start, void *pa_end)
{
  uint64 start = PGROUNDUP((uint64)pa_start);
  uint64 end = PGROUNDDOWN((uint64)pa_end);
  uint64 pages = (end - start) / PGSIZE;
  printf("pages: %d\n", pages);
  uint64 pages_per_cpu = pages / NCPU;
  printf("pages_per_cpu: %d\n", pages_per_cpu);
  uint64 pages_remained = pages % NCPU;
  printf("pages_remained: %d\n", pages_remained);

  char *p = (char*)start;
  for (int i = 0; i < NCPU; ++i) {
    for (int j = 0; j < pages_per_cpu; ++j, p += PGSIZE) {
      kfree(p);
    }

    // first pages_remained cpu has an extra page
    if (i < pages_remained) {
      kfree(p);
      p += PGSIZE;
    }
  }
}

// Free the page of physical memory pointed at by pa,
// which normally should have been returned by a
// call to kalloc().  (The exception is when
// initializing the allocator; see kinit above.)
void
kfree(void *pa)
{
  struct run *r;

  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  // Fill with junk to catch dangling refs.
  memset(pa, 1, PGSIZE);

  r = (struct run*)pa;

  push_off();
  int id = cpuid();
  pop_off();

  acquire(&kmem.locks[id]);
  r->next = kmem.freelists[id];
  kmem.freelists[id] = r;
  release(&kmem.locks[id]);
}

// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.
void *
kalloc(void)
{
  struct run *r = nullptr;

  push_off();
  int id = cpuid();
  pop_off();

  for (int i = 0; i < NCPU && !r; ++i) {
    acquire(&kmem.locks[id]);
    r = kmem.freelists[id];
    if(r) {
      kmem.freelists[id] = r->next;
    }
    release(&kmem.locks[id]);
    id = (id + 1) % NCPU;
  }

  if(r)
    memset((char*)r, 5, PGSIZE); // fill with junk
  return (void*)r;
}
