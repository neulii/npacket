#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <ncurses.h>
#include <pcap.h>
#include <time.h>

#include "parsingPrinting.h"

//Type for filtering cli
typedef struct
{
    uint8_t srcip[4];
    uint8_t dstip[4];
    
    
} Filters;

bool pauseOutput = false;

char selInterf[50];
char srcip[20];

char parameterBuffer[20];

pcap_if_t *alldevs = NULL;                 //all interfaces
pcap_if_t *dev = NULL;                     //interface for working with
pcap_t *handle = NULL;

char errbuf[PCAP_ERRBUF_SIZE];      //errorbuffer for pcap

size_t frameArraySize = 100;

EthernetFrame *capturedFrames = NULL;   //all Frames that are captured
EthernetFrame *framesToDisplay = NULL;

WINDOW *windowFrame = NULL;
WINDOW *windowText = NULL;

long frameCounter = 0;

void printEthernetFramesToWindow(WINDOW *win, EthernetFrame* frames, size_t start, size_t end);
void copyVisibleFramesToArray(EthernetFrame *captured, EthernetFrame *framesToDisplay);
void togglePause(void);
int initNcurses(void);
void cleanUp(void);
int textToIP(char* textIP, uint8_t* srcip);

int main(int argc, const char* argv[])
{

    //when interface detection fails
    if (pcap_findalldevs(&alldevs, errbuf) != 0) {
        printf("%s\n", errbuf);
        return 1;
    }

/*
TODO:

npacket -i eno1 -srcip 10.0.10.1 -dstip 194.12.33.2
npacket -i eno1 -srcmac c8:d9:d2:2b:54:57  
npacket -i eno1 -ether 0x0800 
npacket -i eth0 tcp

*/
    Filters cliFilters;
    
    //TODO parameters dynamically in Array...
    if(argc==1)
    {
        printf("usage: npacket -i [interfacename] -src [src-ip] -dst [dst-ip]\n\n");

        for (dev = alldevs; dev != NULL; dev = dev->next)
        {
           printf("%s  //  ", dev->name);

            if (dev->description != NULL)
            {
                printf("%s\n", dev->description);
            }
            else
            {
                printf("\n");
            }
        }
        // //TEMP FOR DEVELOPING
        // if(alldevs == NULL)
        // {
        //     cleanUp();
        //     return EXIT_FAILURE;
        // }
       
        //return 0;

        return EXIT_FAILURE;
    }
    
    //check program parameters
    if(argc>1)
    {
        
        //check paramters if too long
        for(size_t i = 1; i < (size_t)argc; i++)
        {
            //printf("%s\n", argv[i]);

            //check parameters for length
            if (strlen(argv[i]) >= sizeof parameterBuffer)
            {
                printf("Argument %lu too long!!", i);
                
                cleanUp();

                return EXIT_FAILURE;
            }
        }
        
        //check parameters
        for(size_t i = 1; i < (size_t)argc; i++)
        {
            //process interface
            if(strcmp("-i", argv[i]) == 0)
            {
                //There must be enough arguments; otherwise, this will lead to errors.
                //npacket -i   -> error 
                
                //check if enough parameters for i
                if(argc <= (int)(i+1))
                {
                    printf("No parameter for interface!!\n");
                    printf("usage: npacket -i [interfacename] -src [src-ip] -dst [dst-ip]\n\n");
                    cleanUp();
                
                    return EXIT_FAILURE;
                }
                
                printf("interface: %s\n", argv[i+1]);
                
                strcpy(selInterf, argv[i+1]);

                i++;    //next parameter is the interface in text
            }
            //process srcip parameter
            else if (strcmp("-srcip", argv[i]) == 0)
            {
                //check if enough parameters
                if(argc <= (int)(i+1))
                {
                    printf("No parameter for srcip!!\n");
                    printf("usage: npacket -i [interfacename] -src [src-ip] -dst [dst-ip]\n\n");
                    cleanUp();
                
                    return EXIT_FAILURE;
                }




                printf("srcip: %s\n", argv[i+1]);
                strcpy(srcip, argv[i+1]);
                if(textToIP(srcip,cliFilters.srcip))
                {
                    cleanUp();
                    
                    return EXIT_FAILURE;
                }
                else
                {
                    printf("alles gut");
                }
                i++;    //next parameter is the srcip in text
            

            }
            
            //if no parameter dont matches
            else
            {
                printf("parameter not found...\n");
                printf("usage: npacket -i [interfacename] -src [src-ip] -dst [dst-ip]\n\n");

                cleanUp();
                
                return EXIT_FAILURE;
            }
        }

        
    }



    if(initNcurses() == -1)
    {

        cleanUp();
        return EXIT_FAILURE;

    };
    
    const unsigned char *buffer;    //buffer for getting data from NIC

    //create pcap handle
    handle = pcap_open_live(
        selInterf, // interfaceName
        65535, // bufferSize
        1,     // promiscouse Mode=1
        1,  // timeout
        errbuf
    );
    
    if (handle == NULL)
    {
        printf("Fehler: %s\n", errbuf);
        cleanUp();
        return EXIT_FAILURE;
    }

    if(pcap_setnonblock(handle, 1, errbuf) == -1)
    {
        printf("Fehler: %s\n", errbuf);
        cleanUp();
        return EXIT_FAILURE;
    }

    struct pcap_pkthdr *header;

    capturedFrames = malloc(sizeof(EthernetFrame) * frameArraySize);
    if(capturedFrames == NULL)
    {
        cleanUp();
        return EXIT_FAILURE;
    }

    //starting Time
    struct timespec startCapturing;     //time of Starting the capturing Loop
    struct timespec timeStampFrame;     //time of the Capturering
    
    //time for refreshing output
    struct timespec lastRefresh;
    struct timespec now;
    
    //refreshing in nanoseconds
    long long refreshingIntervall = 10000000;
    clock_gettime(CLOCK_MONOTONIC, &lastRefresh);
    
    int ch = 0;
   
    
    bool running = true;
    
    //get Time when capturing starts
    clock_gettime(CLOCK_REALTIME, &startCapturing);

    while(running)
    {
        clock_gettime(CLOCK_MONOTONIC, &now);
        int64_t elapsedNs = ((int64_t)now.tv_sec - lastRefresh.tv_sec) * 1000000000LL + now.tv_nsec - lastRefresh.tv_nsec;

        EthernetFrame frame = {0};

        ch = getch();
        if(ch == 'q')
        {
            //break;
            running = false;
            cleanUp();
            return(EXIT_SUCCESS);
        }
        // if(ch == ERR)
        // {
        //  if no input -> no action
        // }
        
        if(ch == 'p')
        {
            togglePause();
        }

        if(ch == KEY_UP)
        {
            init_pair(1, COLOR_WHITE, COLOR_BLUE);
        }
        if(ch == KEY_DOWN)
        {
            init_pair(1, COLOR_WHITE, COLOR_YELLOW);
        } 
    
        //check array for saving frames if size is large enough
        size_t arrayFrameBuffer = 10;
        size_t sizeNewMemory = 100;

        if(frameCounter + arrayFrameBuffer >= frameArraySize)
        {
            EthernetFrame *temp = realloc(capturedFrames, sizeof(capturedFrames[0]) * (frameArraySize + sizeNewMemory));

            if(temp==NULL)
            {
                printf("Error when allocating new Memory for frames...");
                //free(capturedFrames);
                cleanUp();
                return EXIT_FAILURE;
            }
            else
            {
                capturedFrames = temp;
                frameArraySize = frameArraySize + sizeNewMemory;
            }

        }

        int result = pcap_next_ex(handle, &header, &buffer);

        if(result==-1)
        {
            perror("Error when Reading Data...");
            cleanUp();
            return EXIT_FAILURE;
        }
        //no packet
        else if (result==0)
        {
            continue;
        }

        //frame.size = recvfrom(sock_raw,buffer,sizeof(buffer), 0, NULL, NULL);
        frame.size = header->len;

        //save timestamp
        clock_gettime(CLOCK_REALTIME, &timeStampFrame);

        frame.timestamp.tv_sec = timeStampFrame.tv_sec - startCapturing.tv_sec;
        frame.timestamp.tv_nsec = timeStampFrame.tv_nsec - startCapturing.tv_nsec;

        //check if buffer is long enough
        if (header->caplen < 14)
        {
            continue;
        }

        //parsing ethernet data from buffer to Frame
        parseBufferToFrame(&frame, buffer);

        frame.frameNr = frameCounter;

        //converts 2 bytes in one datatype for comparing in switch
        int16_t etherType = ((uint16_t)frame.type[0] << 8) | frame.type[1];

        switch (etherType)
        {
            //if IP Protocol 0x0800
            case TYPE_IPV4:
                //check if header is long enough
                // 14 Bytes Ethernet
                // + 16 Bytes Position der Zieladresse innerhalb von IPv4
                // +  4 Bytes Zieladresse
                // = 34 benötigte Bytes
                if(header->caplen < 34)
                {
                    continue;
                }

                IPV4 *packet = malloc(sizeof *packet);
                if (packet == NULL) {
                    cleanUp();
                    return EXIT_FAILURE;
                }

                frame.nextLayer = packet;
                parseBufferToPacket(packet, buffer);

                break;

            //if ARP Protocol 0x0806
            case TYPE_ARP:
                //create frame for access (because its from a void pointer)
                //just code ... isnt implemented
                //ARP *ARPpacket= frame.nextLayer;

                //IPV4 Protocol - Type
                //memcpy(&packet->protocol[0], &buffer[posIPV4 + IP_PROT_OFFSET], sizeof (packet->protocol[0]) * IP_PROT_LENGTH);

                // -> here print the specific part

                //printOutputLine(&frame);
                break;
            default:
                break;
        }

        capturedFrames[frameCounter] = frame;
        frameCounter++;

        //wprintw(windowText, "\n");

        //int x = getcurx(windowText);
        //int y = getcury(windowText);

        //mvwchgat(windowText, cursorLine, 0, width, A_NORMAL, 2, NULL);
        //mvwchgat(windowText, cursorLine, 0, width, A_NORMAL, 1, NULL);

        //wmove(windowText,y,0);

        //print the last frames
        unsigned int showingItems = 50;

        unsigned int startPrinting = 0;

        if (frameCounter < showingItems)
        {
            startPrinting = 0;
        }
        else
        {
            startPrinting = frameCounter-showingItems;
        }
        
        if(elapsedNs >= refreshingIntervall)
        {
            if(!pauseOutput)
            {

                printEthernetFramesToWindow(windowText, capturedFrames,startPrinting, frameCounter);
                
                box(windowFrame, 0,0);
                
                wrefresh(windowFrame);
                wrefresh(windowText);
                
                refresh();          // writes the windows
                lastRefresh=now;
            }
        }
    }

    cleanUp();

    return 0;
}

void cleanUp(void)
{
    if(handle != NULL)
    {
        pcap_close(handle);
    }
    pcap_freealldevs(alldevs);

    for(long i = 0; i < frameCounter; i++)
    {
        free(capturedFrames[i].nextLayer);
    }

    free(capturedFrames);

    delwin(windowText);
    delwin(windowFrame);

    endwin();
}

void printEthernetFramesToWindow(WINDOW *win, EthernetFrame* frames, size_t start, size_t end)
{
    wmove(win,0,0); //beginning left top

    for(size_t i = start; i < end; i++)
    {
        int16_t etherType = ((uint16_t)frames[i].type[0] << 8) | frames[i].type[1];

        char *outputEthernet = buildEthernetOutput(&frames[i]);
        if(outputEthernet == NULL)
        {
           return;
        }

        char *outputIPv4;

        switch (etherType)
        {
            case 0x0800:

                IPV4 *packet = frames[i].nextLayer;

                switch (*packet->protocol)
                {
                    case IPV4_TCP:
                        outputIPv4 = buildIPv4Output(&frames[i]);
                        if(outputIPv4 == NULL)
                        {
                            free(outputEthernet);
                            return;
                        }
                        //init_pair(1, COLOR_WHITE, COLOR_BLUE);
                        wattron(win,COLOR_PAIR(2));
                        wprintw(win, "%s || TCP || %s\n",outputEthernet, outputIPv4);
                        //wrefresh(win);
                        wattroff(win,COLOR_PAIR(1));
                        free(outputIPv4);

                        break;
                    case IPV4_UDP:
                        wattron(win,COLOR_PAIR(3));
                        wprintw(win, "%s || UDP\n", outputEthernet);
                        wattroff(win,COLOR_PAIR(1));
                        break;

                    case IPV4_ICMP:
                        wattron(win,COLOR_PAIR(8));
                        wprintw(win, "%s || ICMP\n", outputEthernet);
                        wattroff(win,COLOR_PAIR(1));
                        break;

                    default:
                        wattron(win,COLOR_PAIR(1));
                        wprintw(win, "%s || IPV4 == not parsed yet ==\n", outputEthernet);
                        wattroff(win,COLOR_PAIR(1));

                        break;
                }

                break;

            case TYPE_ARP:
                wattron(win,COLOR_PAIR(4));
                wprintw(win, "%s || ARP\n", outputEthernet);
                wattroff(win,COLOR_PAIR(1));

                break;


            default:
                wattron(win,COLOR_PAIR(5));
                wprintw(win, "%s || ALL THE REST\n", outputEthernet);
                wattroff(win,COLOR_PAIR(1));

            break;
        }

        free(outputEthernet);
        //free(outputIPv4);
    }

    return;
}

void copyVisibleFramesToArray(EthernetFrame *captured, EthernetFrame *framesToDisplay)
{

}

void togglePause()
{
    if(pauseOutput)
        pauseOutput = false;
    else
        pauseOutput = true;
}

int initNcurses(void)
{
    initscr();
    noecho();
    curs_set(0);

    if(has_colors() == FALSE)
    {
        printf("your Terminal does not support colors!!");
        return EXIT_FAILURE;
    }
    start_color();

    #define COLOR_ORANGE 10

    init_color(COLOR_ORANGE, 1000, 647, 0);

    init_pair(1, COLOR_WHITE, COLOR_BLACK);
    init_pair(2, COLOR_WHITE, COLOR_BLUE);
    init_pair(3, COLOR_WHITE, COLOR_RED);
    init_pair(4, COLOR_WHITE, COLOR_YELLOW);
    init_pair(5, COLOR_WHITE, COLOR_GREEN);
    init_pair(6, COLOR_WHITE, COLOR_MAGENTA);
    init_pair(7, COLOR_WHITE, COLOR_CYAN);
    init_pair(8, COLOR_WHITE, COLOR_ORANGE);
    //init_pair(8, COLOR_WHITE,3);

    int terminalX = COLS;
    int terminalY = LINES;

    int windowX = 2;
    int windowY = 2;
    int width = terminalX-4;
    int height = terminalY-5;
    //int height = 20; //test height

    windowFrame = newwin(height, width, windowY, windowX);
    if (windowFrame == NULL)
    {
        cleanUp();
        return EXIT_FAILURE;
    }

    windowText = derwin(windowFrame, height - 2, width - 2, 1, 1);
    if (windowText == NULL)
    {
        cleanUp();
        return EXIT_FAILURE;
    }
    
    keypad(stdscr, TRUE);           //for special keys
    nodelay(stdscr,true);
    
    return EXIT_SUCCESS;
}

int textToIP(char* textIP, uint8_t* srcip)
{

    if(textIP != NULL)
    {
        //printf("%s\n", textIP);
        char* input = textIP;
        char* token;
        
        int i = 0;
        
        while( (token = strtok(input,".")) != NULL)
        {
            input = NULL;
            
            int oct = atoi(token);
            if(oct<0 || oct>255)
            {
                printf("ip address not allowed!\n");
                return EXIT_FAILURE;
            }
            srcip[i] = oct;
            
            //printf("%d\n", oct);
            
            if(i<3)
            i++;
            
        }

        if(i==3)
            return EXIT_SUCCESS;
            
        else
        {

            printf("ip address not allowed!\n");
            return EXIT_FAILURE;
        }

    }
    else
    {
        return EXIT_FAILURE;
    }
        
}