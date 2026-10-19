#include "kernel/types.h"
#include "user/user.h"

int
main(void)
 {
   int pid;
   
   printf("Testing priority_fork()\n");
   
   //Test inputs
   pid = priority_fork(5);
   
   if(pid < 0){
    printf("Error:priority_fork(5) failed\n");
    exit(1);
   }
   
   if(pid == 0){
    printf("Child created successfully\n");
    printf("Child PID: %d\n", getpid());
    exit(0);
   }
  
   wait(0);
 
   printf("Parent: Child finished\n");

   int result1 = priority_fork(20);
   int result2 = priority_fork(-1);

   printf("priority_fork(20) returned: %d\n", result1);
   printf("priority_fork(-1) returned: %d\n", result2);

   exit(0);

 } 
