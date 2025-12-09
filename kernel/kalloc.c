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
  struct spinlock lock;
  struct run *freelist;
} kmem;

struct spinlock pg_ref_lock;
int pg_ref_cnt[(PHYSTOP - KERNBASE) / PGSIZE];

void
kinit()
{
  initlock(&kmem.lock, "kmem");
  initlock(&pg_ref_lock, "refcnt");
  memset(pg_ref_cnt, 0, sizeof(pg_ref_cnt));
  freerange(end, (void*)PHYSTOP);
}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)PGROUNDUP((uint64)pa_start);
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE)
    kfree(p);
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
  // int ref_cnt = 0;
  acquire(&pg_ref_lock);
  // if ((uint64)pa >= KERNBASE && (uint64)pa < PHYSTOP) {
  int ref_cnt = pg_ref_cnt[((uint64)pa - KERNBASE) / PGSIZE];
  if (ref_cnt > 0) {
    pg_ref_cnt[((uint64)pa - KERNBASE) / PGSIZE]--;
    ref_cnt--;
  }
  // }
  release(&pg_ref_lock);
  if (ref_cnt > 0)
    return;

  memset(pa, 1, PGSIZE);

  r = (struct run*)pa;

  acquire(&kmem.lock);
  r->next = kmem.freelist;
  kmem.freelist = r;
  release(&kmem.lock);
}

// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.
void *
kalloc(void)
{
  struct run *r;

  acquire(&kmem.lock);
  r = kmem.freelist;
  if(r)
    kmem.freelist = r->next;
  release(&kmem.lock);
  if (r)
    pg_ref_cnt[((uint64)r - KERNBASE) / PGSIZE] = 1;
  if(r)
    memset((char*)r, 5, PGSIZE); // fill with junk
  return (void*)r;
}
