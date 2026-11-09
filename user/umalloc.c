#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/param.h"

// Memory allocator by Kernighan and Ritchie,
// The C programming Language, 2nd ed.  Section 8.7.

typedef long Align;

union header {
  struct {
    union header *ptr;
    uint size;
  } s;
  Align x;
};

typedef union header Header;

static Header base;
static Header *freep;

void
free(void *ap)
{
  Header *bp, *p;

  bp = (Header *)ap - 1;
  for (p = freep; !(bp > p && bp < p->s.ptr); p = p->s.ptr)
    if (p >= p->s.ptr && (bp > p || bp < p->s.ptr))
      break;
  if (bp + bp->s.size == p->s.ptr) {
    bp->s.size += p->s.ptr->s.size;
    bp->s.ptr = p->s.ptr->s.ptr;
  } else
    bp->s.ptr = p->s.ptr;
  if (p + p->s.size == bp) {
    p->s.size += bp->s.size;
    p->s.ptr = bp->s.ptr;
  } else
    p->s.ptr = bp;
  freep = p;
}

static Header *
morecore(uint nu)
{
  char *p;
  Header *hp;

  if (nu < 4096)
    nu = 4096;
  p = sbrk(nu * sizeof(Header));
  if (p == SBRK_ERROR)
    return 0;
  hp = (Header *)p;
  hp->s.size = nu;
  free((void *)(hp + 1));
  return freep;
}

void *
malloc(uint nbytes)
{
  Header *p, *prevp;
  uint nunits;

  nunits = (nbytes + sizeof(Header) - 1) / sizeof(Header) + 1;
  if ((prevp = freep) == 0) {
    base.s.ptr = freep = prevp = &base;
    base.s.size = 0;
  }
  for (p = prevp->s.ptr;; prevp = p, p = p->s.ptr) {
    if (p->s.size >= nunits) {
      if (p->s.size == nunits)
        prevp->s.ptr = p->s.ptr;
      else {
        p->s.size -= nunits;
        p += p->s.size;
        p->s.size = nunits;
      }
      freep = prevp;
      return (void *)(p + 1);
    }
    if (p == freep)
      if ((p = morecore(nunits)) == 0)
        return 0;
  }
}

//Free list allocatar

#define BLOCK_PAGE_SIZE 4096
#define MIN_BLOCK_SIZE 16
#define NUM_BLOCK_CLASSES 9

typedef struct Block {
  struct Block *next;
 } Block;

static Block *block_free_lists[NUM_BLOCK_CLASSES];

#define MAX_BLOCK_PAGES 1024

typedef struct PageInfo {
  char *page;
  int block_size;
  struct PageInfo *next;
} PageInfo;

static PageInfo page_info_table[MAX_BLOCK_PAGES];
static int page_info_count = 0;
static PageInfo *page_list = 0;

static int
register_block_page(char *page, int size)
{
  if (page_info_count >= MAX_BLOCK_PAGES)
    return -1;

  PageInfo *info = &page_info_table[page_info_count];
  page_info_count++;

  info->page = page;
  info->block_size = size;
  info->next = page_list;
  page_list = info;

  return 0;
}

void *
block_alloc(int nbytes)
{
  if (nbytes <= 0 || nbytes > BLOCK_PAGE_SIZE)
    return 0;

  int size = MIN_BLOCK_SIZE;
  int index = 0;

  // Round up to the next supported block size.
  while (size < nbytes) {
    size *= 2;
    index++;
  }

  // If no free blocks exist, allocate a new page.
  if (block_free_lists[index] == 0) {

// Align the program break to a page boundary.
uint64 current = (uint64)sbrk(0);

if ((char *)current == SBRK_ERROR)
  return 0;

uint64 padding =
  (BLOCK_PAGE_SIZE - (current % BLOCK_PAGE_SIZE))
  % BLOCK_PAGE_SIZE;

if (padding > 0) {
  if (sbrk(padding) == SBRK_ERROR)
    return 0;
}

// Allocate one aligned page.
char *page = sbrk(BLOCK_PAGE_SIZE);

if (page == SBRK_ERROR)
  return 0;

// Record the page's block size.
if (register_block_page(page, size) < 0)
  return 0;

int num_blocks = BLOCK_PAGE_SIZE / size;
    // Divide the page into fixed-size blocks.
    for (int i = 0; i < num_blocks; i++) {
      Block *block = (Block *)(page + i * size);
      block->next = block_free_lists[index];
      block_free_lists[index] = block;
    }
  }

  // Remove one block from the free list.
  Block *result = block_free_lists[index];
  block_free_lists[index] = result->next;

  return (void *)result;
}

void
block_free(void *ptr)
{
  if (ptr == 0)
    return;

  PageInfo *info = page_list;

  // Find the page containing this block.
  while (info != 0) {
    if ((uint64)ptr >= (uint64)info->page &&
        (uint64)ptr < (uint64)info->page + BLOCK_PAGE_SIZE)
      break;

    info = info->next;
  }

  // Pointer does not belong to our allocator.
  if (info == 0)
    return;

  int size = MIN_BLOCK_SIZE;
  int index = 0;

  // Determine the correct free-list index.
  while (size < info->block_size) {
    size *= 2;
    index++;
  }

  // Return the block to its free list.
  Block *block = (Block *)ptr;
  block->next = block_free_lists[index];
  block_free_lists[index] = block;
}
