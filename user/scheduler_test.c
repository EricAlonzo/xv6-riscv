
#include "kernel/types.h"
#include "user/user.h"

#define NUM_CHILDREN 8
#define DEFAULT_LIMIT 1000000


// Calculate base raised to exp
int
power(int base, int exp)
{
  int result = 1;

  for(int i = 0; i < exp; i++){
    result *= base;
  }

  return result;
}

// Check whether a number is an Armstrong number
int
is_armstrong(int num)
{
  int temp = num;
  int digits = 0;
  int sum = 0;

  while(temp > 0){
    digits++;
    temp /= 10;
  }

  temp = num;

  while(temp > 0){
    int digit = temp % 10;
    sum += power(digit, digits);
    temp /= 10;
  }

  return sum == num;
}

// Count Armstrong numbers between 2 and LIMIT
int
count_armstrong(int limit)
{
  int count = 0;

  for(int i = 2; i <= limit; i++){
    if(is_armstrong(i)){
      count++;
    }
  }

  return count;
}
// Append text to a message buffer
int
append_text(char *buf, int pos, const char *text)
{
  while(*text){
    buf[pos++] = *text++;
  }

  return pos;
}

// Append a nonnegative integer to a message buffer
int
append_number(char *buf, int pos, int num)
{
  char digits[16];
  int n = 0;

  if(num == 0){
    buf[pos++] = '0';
    return pos;
  }

  while(num > 0){
    digits[n++] = '0' + (num % 10);
    num /= 10;
  }

  while(n > 0){
    buf[pos++] = digits[--n];
  }

  return pos;
}
int
main(int argc, char *argv[])
{
  int limit = DEFAULT_LIMIT;
  int priorities[NUM_CHILDREN] = {0, 0, 5, 5, 10, 10, 15, 15};
  int debug_mode = 1;
  int created = 0;
  // Use default limit unless user provides another value
if(argc > 1){
  limit = atoi(argv[1]);
}
  if(limit < DEFAULT_LIMIT){
  printf("LIMIT must be at least 1000000\n");
  exit(1);
}

// Ask the user to select debug mode
char input[16];

printf("Enter a Debug Value (Must be either 0 or 1):\n");
gets(input, sizeof(input));

debug_mode = atoi(input);

// Match the sample's invalid-value behavior
if(debug_mode != 0 && debug_mode != 1){
  printf("Invalid Debug Value! Continuing with debug=1\n");
  debug_mode = 1;
}

if(debug(debug_mode) < 0){
  printf("Failed to set debug mode\n");
  exit(1);
}

  int start = uptime();

  // Create 8 child processes
for(int i = 0; i < NUM_CHILDREN; i++){
  int pid = priority_fork(priorities[i]);

  if(pid < 0){
    printf("Failed to create child %d\n", i);
    break;
  }

  if(pid == 0){
  int count = count_armstrong(limit);
  int elapsed = uptime() - start;

  char message[256];
  int pos = 0;

  pos = append_text(message, pos, "Process ");
  pos = append_number(message, pos, getpid());
  pos = append_text(message, pos, ":\n");

  pos = append_text(message, pos,
                    "Number of Armstrong Numbers between 2 and ");
  pos = append_number(message, pos, limit);
  pos = append_text(message, pos, ": ");
  pos = append_number(message, pos, count);
  pos = append_text(message, pos, "\n");

  pos = append_text(message, pos,
                    "Time for process to complete:");
  pos = append_number(message, pos, elapsed);
  pos = append_text(message, pos, "ticks\n");

  message[pos] = '\0';
 console_print(message);

  exit(0);
}
created++;

// Build the complete fork message
char fork_message[128];
int pos = 0;

pos = append_text(fork_message, pos,
                  "Forking a process with PID: ");
pos = append_number(fork_message, pos, pid);
pos = append_text(fork_message, pos, " and Priority: ");
pos = append_number(fork_message, pos, priorities[i]);
pos = append_text(fork_message, pos, "\n");

fork_message[pos] = '\0';

// Print using the same kernel lock as scheduler debug messages
console_print(fork_message);
  }
// Wait for all created child processes
for(int i = 0; i < created; i++){
  wait(0);
}


// Restore normal scheduler mode
debug(0);


exit(0);
}
