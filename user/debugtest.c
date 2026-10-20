#include "kernel/types.h"
#include "user/user.h"

int
main(void)
  {
    int result;
    result = debug(1);
    printf("debug(1) returned: %d\n", result);

    result = debug(0);
    printf("debug(0) returned: %d\n", result);

    result = debug(1000);
    printf("debug(1000) returned: %d\n", result);

    result = debug(-1);
    printf("debug(-1) returned: %d\n", result);

    exit(0);

  }
