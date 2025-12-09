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


#ifdef LAB_LOCK
#endif

void freerange_multi(void *pa_start, void* pa_end);

struct {
  struct spinlock lock;
  struct run *freelist;
} kmems[NCPU];

void
kinit()
{
  initlock(&kmem.lock, "kmem");

  for (int i = 0; i < NCPU; i++) {
    initlock(&(kmems[i].lock), "kmem");
  }
  // for (int i = 0; i < NCPU; i++) {
  //   printf("freelist %p\n", kmems[i].freelist);
  // }
  // freerange(end, (void*)PHYSTOP);
  freerange_multi(end, (void*)PHYSTOP);

}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)PGROUNDUP((uint64)pa_start);
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE)
    kfree(p);
}

void kfree_multi(void* pa, int core_idx) {
  struct run* r;

  r = (struct run*)pa;
  
  acquire(&kmems[core_idx].lock);
  
  r->next = kmems[core_idx].freelist;
  kmems[core_idx].freelist = r;
  
  release(&kmems[core_idx].lock);
}

struct run* kalloc_multi(int core_id) {
  struct run* r;
  
  acquire(&kmems[core_id].lock);
  r = kmems[core_id].freelist;
  if (r) {
    kmems[core_id].freelist = r->next;
  }
  release(&kmems[core_id].lock);

  if (!r) {
    push_off();
    struct run* p = 0;
    // acquire(&kmem.lock);
    
    for (int idx = 0; idx < NCPU; idx++) {
      if (idx == core_id) continue;
      acquire(&kmems[idx].lock);
      r = kmems[idx].freelist;
      if (r) {
        p = r;
        for (int i = 0; i < 4 && p; i++, p = p->next) {
          if (i == 3 || !p->next) break;
        }
        kmems[idx].freelist = p->next;
      }
      release(&kmems[idx].lock);
      if (r) {
        break;
      }
    }

    if (r) {
      acquire(&kmems[core_id].lock);
      p->next = kmems[core_id].freelist;
      kmems[core_id].freelist = r->next;
      release(&kmems[core_id].lock);
    }
    
    // release(&kmem.lock);
    pop_off();
  }

  // if (!r) {
  //   acquire(&kmem.lock);

  //   for (int i = 0; i < NCPU; i++) {
  //     if (i < core_id) {
  //       acquire(&kmems[i].lock);
  //       acquire(&kmems[core_id].lock);
        
  //       r = kmems[i].freelist;
  //       if (r) {
  //         struct run* p;
  //         int cnt = 1;
  //         for (p = r->next; p; p = p->next) {
  //           cnt++;
  //           if (cnt >= 4 || !p->next) {
  //             break;
  //           }
  //         }
  //         if (p) {
  //           kmems[i].freelist = p->next;
  //           p->next = kmems[core_id].freelist;
  //           kmems[core_id].freelist = r->next;
  //         } else {
  //           kmems[i].freelist = r->next;
  //         }
  //       }
        
  //       release(&kmems[core_id].lock);
  //       release(&kmems[i].lock);
  //     } else if (i > core_id) {
  //       acquire(&kmems[core_id].lock);
  //       acquire(&kmems[i].lock);
  //       r = kmems[i].freelist;
  //       if (r) {
  //         struct run* p;
  //         int cnt = 1;
  //         for (p = r->next; p; p = p->next) {
  //           cnt++;
  //           if (cnt >= 4 || !p->next) {
  //             break;
  //           }
  //         }
  //         if (p) {
  //           kmems[i].freelist = p->next;
  //           p->next = kmems[core_id].freelist;
  //           kmems[core_id].freelist = r->next;
            
  //         } else {
  //           kmems[i].freelist = r->next;
  //         }
  //       }
  //       release(&kmems[i].lock);
  //       release(&kmems[core_id].lock);
  //     }
  //     if (r) {
  //       break;
  //     }
  //   }

  //   release(&kmem.lock);
  // }
  

  return r;
}

void freerange_multi(void *pa_start, void* pa_end) {
  // printf("pa_start %p, pa_end %p\n", pa_start, pa_end);
  char* base = (char*)PGROUNDUP((uint64)pa_start);
  char* p = base;
  int cnt[NCPU];
  memset(cnt, 0, sizeof(cnt));

  // char* top = (char*)PGROUNDDOWN((uint64)pa_end);
  // int per_cpu_pg_num = (top - base) / PGSIZE / NCPU;
  // printf("per_cpu_pg_num %d\n", per_cpu_pg_num);
  // for (int i = 0; i < NCPU; i++) {
  //   p = (char*)(base + i * per_cpu_pg_num * PGSIZE);
  //   for (int k = 0; k < per_cpu_pg_num; k++) {
  //     kfree_multi(p, i);
  //     p += PGSIZE;
  //   }
  // }

  for (; p + NCPU * PGSIZE <= (char*)pa_end; p += PGSIZE * NCPU) {
    for (int i = 0; i < NCPU; i++) {
      char* free_p = (char*)(p + i * PGSIZE);
      if (free_p + PGSIZE <= (char*)pa_end) {
        kfree_multi(free_p, i);
        cnt[i]++;
      } else {
        break;
      }
    }
  }
  // for (int i = 0; i < NCPU; i++) {
  //   printf("cpu%d pgcnt: %d\n", i, cnt[i]);
  // }
}


// Free the page of physical memory pointed at by pa,
// which normally should have been returned by a
// call to kalloc().  (The exception is when
// initializing the allocator; see kinit above.)
void
kfree(void *pa)
{
  // struct run *r;
  
  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");
  
  // Fill with junk to catch dangling refs.
  memset(pa, 1, PGSIZE);
  
  // r = (struct run*)pa;
  
  // acquire(&kmem.lock);
  // r->next = kmem.freelist;
  // kmem.freelist = r;
  // release(&kmem.lock);

  push_off();
  int core_id = cpuid();
  // kfree_multi(pa, core_id);
  struct run* r;
  
  r = (struct run*)pa;
  
  acquire(&kmems[core_id].lock);
  
  r->next = kmems[core_id].freelist;
  kmems[core_id].freelist = r;
  
  release(&kmems[core_id].lock);
  pop_off();
}

// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.
void *
kalloc(void)
{
  struct run *r;

  // acquire(&kmem.lock);
  // r = kmem.freelist;
  // if(r)
  //   kmem.freelist = r->next;
  // release(&kmem.lock);
  // if(r)
  //   memset((char*)r, 5, PGSIZE); // fill with junk
  // return (void*)r;

  push_off();
  int core_id = cpuid();
  // r = kalloc_multi(core_id);
  pop_off();
  
  acquire(&kmems[core_id].lock);
  r = kmems[core_id].freelist;
  if (r) {
    kmems[core_id].freelist = r->next;
  }
  release(&kmems[core_id].lock);
  
  if (!r) {
    push_off();
    struct run* p = 0;
    // acquire(&kmem.lock);
    
    for (int idx = 0; idx < NCPU; idx++) {
      if (idx == core_id) continue;
      acquire(&kmems[idx].lock);
      r = kmems[idx].freelist;
      if (r) {
        p = r;
        for (int i = 0; i < 4 && p; i++, p = p->next) {
          if (i == 3 || !p->next) break;
        }
        kmems[idx].freelist = p->next;
      }
      release(&kmems[idx].lock);
      if (r) {
        break;
      }
    }
    
    
    if (r) {
      acquire(&kmems[core_id].lock);
      p->next = kmems[core_id].freelist;
      kmems[core_id].freelist = r->next;
      release(&kmems[core_id].lock);
    }
    
    // release(&kmem.lock);
    pop_off();
  }
  
  if (r) {
    memset((char*)r, 5, PGSIZE);
  }
  
  return (void*)r;
}
