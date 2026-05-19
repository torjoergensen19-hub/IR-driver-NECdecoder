#include <stdio.h>
#include <stdlib.h>
#include "pico/stdlib.h"
#define IR_PIN 16
#define STANDBY_TIMEOUT 50000

int* messageReceive() {
    while(true){

        bool standby = true; //Waiting to recieve a message
        bool messageReceived = false; 


        absolute_time_t lastTime = get_absolute_time();
        bool last_ir_signal = gpio_get(IR_PIN);
        

        int count = 0; //Running count of switches in output
        uint static pulse[128]; //Final message array

        //Initial edge has switched to low (Transmission begins)
        if (!last_ir_signal) {

            //Change from standby to active
            printf("start\n");
            standby = false;
            messageReceived = true;

        }        


        while (!standby) {

            absolute_time_t currentTime = get_absolute_time();

            //Enter standby mode if the time since last switch exceeds STANDBY_TIMEOUT
            if ((absolute_time_diff_us(lastTime, currentTime) > STANDBY_TIMEOUT) && (!standby)){
                
                standby = true;
            }

            bool current_ir_signal = gpio_get(IR_PIN);

            //Edge has switched
            if (current_ir_signal != last_ir_signal) {

                //Measure time on the edge
                int64_t time_diff = absolute_time_diff_us(lastTime, currentTime);
                
                //Store time to an array
                pulse[count] = time_diff;
                count++;
                lastTime = currentTime;
        
            }        
            
            last_ir_signal = gpio_get(IR_PIN);
            
        
        }
        //Requires at least one switch and to be in standby in order to return
        if (messageReceived){
            //Includes a 100ms bit to signal the end of the message
            pulse[count] = 100000; 
            //return address of message
            return(pulse);
        }
    }
}

uint32_t NECdecode(int* messagePointer, int messageSize) 
{
    uint32_t decodedMessage = 0;
    //Test for leader pulse and framestart
    bool leaderPulse = false;
    bool frameStart = false;
    #define leaderPulseDuration 9000
    #define leaderPulseBuffer 500
    if (abs(messagePointer[0] - leaderPulseDuration) < leaderPulseBuffer){
        leaderPulse = true;
    }


    #define frameStartDuration 4500
    #define frameStartBuffer 500
    if (abs(messagePointer[1] - frameStartDuration) < frameStartBuffer){
        frameStart = true;
    }

    #define shortPulse 562
    #define shortPulseBuffer 200
    #define longPulse 1688
    #define longPulseBuffer 300

    //Message data is divided into pairs of two
    for (int i =1; i < messageSize/2 ; i++)
    {
        /*logical data is initialized by a short pulse: 
            Logical '0' – a 562.5µs pulse burst followed by a 562.5µs space
            Logical '1' – a 562.5µs pulse burst followed by a 1.6875ms space 
            End of message - 562.5us pulse burst */
        if ((messageSize/2 - i) < 1) {
            printf("Message is an odd length\n");
            break;
        }
        if (abs(messagePointer[2*i] - shortPulse) < shortPulseBuffer){ //Confirms logic data
            if (i == messageSize - 1) {
                break;
            }
            if (abs(messagePointer[2*i+1] - shortPulse) < shortPulseBuffer){
                decodedMessage = (0 << (i - 1) ) | decodedMessage; //Logical 0
            }

            if (abs(messagePointer[2*i+1] - longPulse) < longPulseBuffer){
                decodedMessage = (1 << (i - 1) ) | decodedMessage; //Logical 1
            }
           
        }
        //Clearing the message register after processsing
        messagePointer[2*i] = 0;
        messagePointer[2*i+1] = 0;

    }
    return decodedMessage;
}

int main()
{
    //Initializations
    stdio_init_all();
    gpio_init(IR_PIN);
    gpio_set_dir(IR_PIN, GPIO_IN);
    gpio_pull_up(IR_PIN);

    //Ensure serial USB connection before proceeding
    while (!stdio_usb_connected()) {
        sleep_ms(100);
    }
    
    while(true){
        int* ptr = messageReceive();

        printf("Recieved bits as:\n");

        int i =0;
        int currentValue = ptr[i];
        //Wait for end of message
        while (currentValue != 100000){
            printf("%d \n", ptr[i]);

            //Load next value in message
            i++;
            currentValue = ptr[i];
        }
        uint32_t decodedMessage = NECdecode(ptr, i);
        printf("Final message: %X", decodedMessage);
        
    }
    
}
