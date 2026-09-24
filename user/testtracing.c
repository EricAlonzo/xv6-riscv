#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
	int up;
	int pid;
	int parentTrace;
	int childTrace;

	up = uptime();
	printf("Process Uptime: %d\n", up);

	printf("Testing syscalltrace() implementation...\n");
	parentTrace = syscalltrace(1);

	sbrk(0);
	getpid();
	pause(1);

	pid = fork();

	if(pid == 0){
	childTrace = syscalltrace(0);
	pause(5);

	printf("Child Tracking Value: %d\n", childTrace);
	exit(0);
	}else{
	syscalltrace(0);
	printf("Parent Tracking Value: %d\n", parentTrace);
	wait(0);
	
	syscalltrace(1);
	uptime();
	}

	exit(0);
}
