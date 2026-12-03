#include <lib/gcc.h>
#include <lib/x86.h>
#include <lib/debug.h>
#include <lib/spinlock.h>

#include "import.h"

#define PT_PERM_UP  0
#define PT_PERM_PTU (PTE_P | PTE_W | PTE_U)

static spinlock_t pt_lk;

/**
 * Page directory pool for NUM_IDS processes.
 * mCertiKOS maintains one page structure for each process.
 * Each PDirPool[index] represents the page directory of the page structure
 * for the process # [index].
 * In mCertiKOS, we statically allocate page directories, and maintain the second
 * level page tables dynamically.
 * The unsigned int * type is meant to suggest that the contents of the array
 * are pointers to page tables. In reality they are actually page directory
 * entries, which are essentially pointers plus permission bits. The functions
 * in this layer will require casting between integers and pointers anyway and
 * in fact any 32-bit type is fine, so feel free to change it if it makes more
 * sense to you with a different type.
 */
unsigned int *PDirPool[NUM_IDS][1024] gcc_aligned(PAGESIZE);

/**
 * In mCertiKOS, we use identity page table mappings for the kernel memory.
 * IDPTbl is an array of statically allocated identity page tables that will be
 * reused for all the kernel memory.
 * That is, in every page directory, the entries that fall into the range of
 * addresses reserved for the kernel will point to an entry in IDPTbl.
 */
unsigned int IDPTbl[1024][1024] gcc_aligned(PAGESIZE);

/* --------------------------------------------------------------------- */
/* 1. Load a process's page directory into CR3 */
/* --------------------------------------------------------------------- */
void set_pdir_base(unsigned int index)
{
    /* PDirPool[index] points to the first entry of the directory. */
    set_cr3(PDirPool[index]);
}

/* --------------------------------------------------------------------- */
/* 2. Return a raw PDE value */
/* --------------------------------------------------------------------- */
unsigned int get_pdir_entry(unsigned int proc_index, unsigned int pde_index)
{
    return (unsigned int)PDirPool[proc_index][pde_index];
}

/* --------------------------------------------------------------------- */
/* 3. Install a page table (physical page) into a PDE */
/* --------------------------------------------------------------------- */
void set_pdir_entry(unsigned int proc_index, unsigned int pde_index,
                    unsigned int page_index)
{
    PDirPool[proc_index][pde_index] = (unsigned int *)((page_index << 12) | PT_PERM_PTU);
}

/* --------------------------------------------------------------------- */
/* 4. Map a PDE to the identity page table (IDPTbl) */
/* --------------------------------------------------------------------- */
void set_pdir_entry_identity(unsigned int proc_index, unsigned int pde_index)
{
    PDirPool[proc_index][pde_index] =
        (unsigned int *)(((unsigned int)IDPTbl[pde_index] & ~0xFFF) | PT_PERM_PTU);
}

/* --------------------------------------------------------------------- */
/* 5. Remove a PDE */
/* --------------------------------------------------------------------- */
void rmv_pdir_entry(unsigned int proc_index, unsigned int pde_index)
{
    PDirPool[proc_index][pde_index] = 0;
}

/* --------------------------------------------------------------------- */
/* 6. Return a PTE value */
/* --------------------------------------------------------------------- */
unsigned int get_ptbl_entry(unsigned int proc_index, unsigned int pde_index,
                            unsigned int pte_index)
{
    unsigned int *ptbl = (unsigned int *)((unsigned int)PDirPool[proc_index][pde_index] & ~0xFFF);
    return ptbl[pte_index];
}

/* --------------------------------------------------------------------- */
/* 7. Write a PTE */
/* --------------------------------------------------------------------- */
void set_ptbl_entry(unsigned int proc_index, unsigned int pde_index,
                    unsigned int pte_index, unsigned int page_index,
                    unsigned int perm)   /* perm is ignored; we always use PT_PERM_PTU */
{
    unsigned int *ptbl = (unsigned int *)((unsigned int)PDirPool[proc_index][pde_index] & ~0xFFF);
    ptbl[pte_index] = (page_index << 12) | perm;
}

/* --------------------------------------------------------------------- */
/* 8. Install an identity‑mapped PTE in IDPTbl */
/* --------------------------------------------------------------------- */
void set_ptbl_entry_identity(unsigned int pde_index, unsigned int pte_index,
                             unsigned int perm)
{
    IDPTbl[pde_index][pte_index] = (pde_index << 22) | (pte_index << 12) | perm;
}

/* --------------------------------------------------------------------- */
/* 9. Remove a PTE */
/* --------------------------------------------------------------------- */
void rmv_ptbl_entry(unsigned int proc_index, unsigned int pde_index,
                    unsigned int pte_index)
{
    unsigned int *ptbl = (unsigned int *)((unsigned int)PDirPool[proc_index][pde_index] & ~0xFFF);
    ptbl[pte_index] = 0;
}
