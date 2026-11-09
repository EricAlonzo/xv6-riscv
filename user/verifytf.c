#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

#define PAGE_SIZE 4096
#define MAX_BLOCKS 256

void *block_alloc(int nbytes);
void block_free(void *ptr);

int
main(void)
{
  void *blocks[MAX_BLOCKS];
  int count = 0;
  int frames;

  // First allocation
  blocks[0] = block_alloc(28);

  if (blocks[0] == 0) {
    printf("Allocation failed\n");
    exit(1);
  }

  count = 1;
  frames = trackframes();

  printf("First Allocation:\n");
  printf("Allocated 32-byte chunk at %p (page %p)\n",
         blocks[0],
         (void *)((uint64)blocks[0] & ~(PAGE_SIZE - 1)));

  printf("Process page table has %d frames.\n\n", frames);

  // Continue until another frame is allocated.
  while (count < MAX_BLOCKS) {
    void *p = block_alloc(28);

    if (p == 0) {
      printf("Allocation failed\n");
      break;
    }

    blocks[count] = p;
    count++;

    printf("Allocated 32-byte chunk at %p (page %p)\n",
           p,
           (void *)((uint64)p & ~(PAGE_SIZE - 1)));

    int current = trackframes();

    printf("Current page count: %d\n", current);

    if (current > frames)
      break;
  }

  printf("\nFrames allocated: %d\n", count);

  printf("\n================================================= Beginning block_free ============================================\n\n");

  // Free every allocated block.
  for (int i = 0; i < count; i++) {
    void *p = blocks[i];

    block_free(p);

    printf("Freed 32-byte chunk at %p (page %p)\n",
           p,
           (void *)((uint64)p & ~(PAGE_SIZE - 1)));
  }

  printf("All blocks freed.\n");

  exit(0);
}
