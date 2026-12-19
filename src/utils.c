#include "utils.h"
#include <stdio.h>
#include <ctype.h>
#include <string.h>

bool isNumber(char* text, size_t len)
{

    if(text == NULL)
    {
        return EXIT_FAILURE;
    }
    //printf("text: %s\n", text);

    for(size_t i = 0; i < len; i++)
    {
        //printf("isdigit: %i \n", isdigit(text[i]));
        
        if(!isdigit(text[i]))
        {
            return false;
        }
    }

    return true;

}

int textToIP(char* textIP, uint8_t* srcip)
{
    if((textIP != NULL) && (srcip!=NULL))
    {
        printf("%s\n", textIP);
        char* input = textIP;
        char* token;
       
        int i = 0;
        
        while( (token = strtok(input,".")) != NULL)
        {
            //printf("%i\n",i);
            input = NULL;

            if(!isNumber(token,strlen(token)))
            {
                //printf("not a number!!! EXITING\n");
                return EXIT_FAILURE;
            }

            int oct = atoi(token);

            //printf("oct: %i\n", oct);
            if(oct<0 || oct>255)
            {
                printf("ip address not allowed!\n");
                return EXIT_FAILURE;
            }
            srcip[i] = oct;

            i++;
            
        }
        printf("counter: %i\n",i);
        
        if(i==4)
        {
            //printf("numbers: %i\n",i);
            //printf("IP ADDRESS VALID!!!!\n");
            return EXIT_SUCCESS;
        }
        else
        {
            //printf("ip address not allowed!\n");
            return EXIT_FAILURE;
        }
    }
    else
    {
        return EXIT_FAILURE;
    } 
}