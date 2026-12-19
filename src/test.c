#include <stdio.h>
#include <stdlib.h>
#include <string.h>


#include "utils.h"

int main(void)
{

    uint8_t *source[4];

    char* ip = "10.0.10.100";
   
    

    textToIP(ip,source);

    return EXIT_SUCCESS;
}