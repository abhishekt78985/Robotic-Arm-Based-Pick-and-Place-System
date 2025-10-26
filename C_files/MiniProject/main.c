#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include "inc/tm4c123gh6pm.h"
#include "inc/hw_memmap.h"
#include "inc/hw_types.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "driverlib/debug.h"
#include "driverlib/pwm.h"
#include "driverlib/pin_map.h"
#include "inc/hw_gpio.h"
#include "driverlib/rom.h"
#include "driverlib/pin_map.h"
#include <ctype.h>
#include <string.h>


volatile int time_ms = 0;
volatile int time_s = 0;
volatile int test_flag = 0;
volatile int ind = 0;
volatile int pwm_value = 0;


// Added
#define PWM_FREQUENCY 50
volatile uint32_t ui32Load;
volatile uint32_t ui32PWMClock;
//volatile uint8_t ui8Adjust[] = {123, 98, 103, 48, 83, 108};    // PWM adjust variable
//volatile uint8_t ui8Adjust_base[]={123, 98, 103, 48, 83, 108}; //initial PWM width
volatile uint8_t ui8Adjust[]     = {92, 50, 74, 92,106, 71};    // PWM adjust variable
volatile uint8_t ui8Adjust_base[]= {92, 50, 74, 92, 106, 71}; //initial PWM width

// UART Function Declarations
void Init_UART(void);
void UART_TransmitChar(char data);
void UART_TransmitString(const char* str);
void UART_ClearLastChar(void);
void toLowerCase(char* str);
void trimTrailingSpaces(char* str);
void clearBuffer(char* buffer);
void Control_Function(const char* command);

void printPWMAdjustValues(void) {
    char buffer[48];

    // Print current mode/state
    //sprintf(buffer, "Current State: %d\r\n", state);
    //UART0_TransmitString(buffer);

    // Print all motor PWM values
    UART_TransmitString("PWM Adjust Values:\r\n");
    for (int i = 0; i < 6; i++) {
        sprintf(buffer, "Motor %d: %d\r\n", i, ui8Adjust[i]);
        UART_TransmitString(buffer);
    }
}


void delayMs(int n) {
    int i, j;
    for(i = 0; i < n; i++)
        for(j = 0; j < 3180; j++) {}   // Delay loop
}


void init_setup0(){
    for (int index = 0; index < 6; index++){
        switch(index) {
            case 0: PWMPulseWidthSet(PWM1_BASE, PWM_OUT_0, (ui8Adjust_base[index] * ui32Load) / 1000); break;
            case 1: PWMPulseWidthSet(PWM1_BASE, PWM_OUT_1, (ui8Adjust_base[index] * ui32Load) / 1000); break;
            case 2: PWMPulseWidthSet(PWM1_BASE, PWM_OUT_6, (ui8Adjust_base[index] * ui32Load) / 1000); break;
            case 3: PWMPulseWidthSet(PWM1_BASE, PWM_OUT_7, (ui8Adjust_base[index] * ui32Load) / 1000); break;
            case 4: PWMPulseWidthSet(PWM0_BASE, PWM_OUT_4, (ui8Adjust_base[index] * ui32Load) / 1000); break;
            case 5: PWMPulseWidthSet(PWM0_BASE, PWM_OUT_5, (ui8Adjust_base[index] * ui32Load) / 1000); break;
        }
        delayMs(1000);
    }
}



void moveServoToAngle(uint8_t index, float angle_deg_target) {
    if (angle_deg_target < 0) angle_deg_target = 0;
    if (angle_deg_target > 180) angle_deg_target = 180;

    // Convert target angle to pulse width (range: 50 to 125)
    uint8_t target_pulse_width = 50 + (uint8_t)((angle_deg_target * 85.0f) / 180.0f);

    //uint8_t *current_pw = &ui8Adjust[index];
    int step = (ui8Adjust[index] < target_pulse_width) ? 1 : -1;

    while (ui8Adjust[index] != target_pulse_width) {
        ui8Adjust[index]+= step;

        uint32_t pulse = (ui8Adjust[index] * ui32Load) / 1000;

        switch(index) {
            case 0: PWMPulseWidthSet(PWM1_BASE, PWM_OUT_0, pulse); break;
            case 1: PWMPulseWidthSet(PWM1_BASE, PWM_OUT_1, pulse); break;
            case 2: PWMPulseWidthSet(PWM1_BASE, PWM_OUT_6, pulse); break;
            case 3: PWMPulseWidthSet(PWM1_BASE, PWM_OUT_7, pulse); break;
            case 4: PWMPulseWidthSet(PWM0_BASE, PWM_OUT_4, pulse); break;
            case 5: PWMPulseWidthSet(PWM0_BASE, PWM_OUT_5, pulse); break;
        }

        delayMs(20); // Smoothness delay
    }

    char msg[40];
    sprintf(msg, "Moved motor %d to %.1f deg\r\n", index + 1, angle_deg_target);
    UART_TransmitString(msg);
}




// UART Initialization
void Init_UART()
{
    SYSCTL_RCGCUART_R |= 0x01;
    SYSCTL_RCGCGPIO_R |= 0x01;
    GPIO_PORTA_AFSEL_R |= 0x03;  // Only modify PA0 and PA1
    GPIO_PORTA_PCTL_R &= ~0x000000FF; // Clear PCTL for PA0 & PA1
    GPIO_PORTA_PCTL_R |=  0x00000011; // Set PA0 = U0RX, PA1 = U0TX
    GPIO_PORTA_DEN_R |= 0x03;
    //UART0_IBRD_R = 8;
    //UART0_FBRD_R = 44;
    UART0_IBRD_R = 260;
    UART0_FBRD_R = 27;
    UART0_LCRH_R = 0x60;
    UART0_CC_R = 0x0;
    UART0_CTL_R = 0x0301;
    GPIO_PORTA_AMSEL_R = 0;
    UART0_IM_R |= UART_IM_RXIM;
    NVIC_PRI1_R = (NVIC_PRI1_R & 0xFFFF00FF) | 0x00004000;
    NVIC_EN0_R |= (1 << 5);
}

void UART_TransmitChar(char data)
{
    while ((UART0_FR_R & (1 << 5)) != 0);
    UART0_DR_R = data;
}

void UART_TransmitString(const char* str)
{
    while (*str != '\0') {
        UART_TransmitChar(*str);
        str++;
    }
}

void UART_ClearLastChar(void)
{
    UART_TransmitChar('\b');
    UART_TransmitChar(' ');
    UART_TransmitChar('\b');
}

void toLowerCase(char* str)
{
    for (int i = 0; str[i] != '\0'; i++) {
        str[i] = tolower(str[i]);
    }
}

void trimTrailingSpaces(char* str)
{
    int length = strlen(str);
    while (length > 0 && str[length - 1] == ' ') {
        str[length - 1] = '\0';
        length--;
    }
}

void clearBuffer(char* buffer) {
    for (int i = 0; i < 31; i++) {
        buffer[i] = ' ';
    }
}

// UART Receive Interrupt Handler
void UART_Handler(void)
{
    static char buffer[32];
    static int index = 0;
    static int space_flag = 0;
    char received_char;

    if ((UART0_FR_R & (1 << 4)) == 0)
    {
        received_char = UART0_DR_R;

        if (received_char == '\b')
        {
            if (index > 0)
            {
                index--;
                buffer[index] = '\0';
                UART_ClearLastChar();
                space_flag = 0;
            }
        }
        else if (received_char == ' ' || received_char == '\t')
        {
            if (!space_flag && index < sizeof(buffer) - 1)
            {
                buffer[index++] = ' ';
                UART_TransmitChar(' ');
                space_flag = 1;
            }
        }
        else
        {
            /*UART_TransmitChar(received_char);
            if (received_char == '\n' || received_char == '\r')
            {
                buffer[index] = '\0';
                UART_TransmitString("\n");
                trimTrailingSpaces(buffer);
                toLowerCase(buffer);
                Control_Function(buffer);
                index = 0;
                space_flag = 0;
                clearBuffer(buffer);
            }*/
            UART_TransmitChar(received_char);
            if (received_char == '\n' || received_char == '\r') {
                buffer[index] = '\0';
                trimTrailingSpaces(buffer);
                toLowerCase(buffer);

                if (strlen(buffer) > 0) {
                    UART_TransmitString("\n");
                    Control_Function(buffer);
                }

                index = 0;
                space_flag = 0;
                clearBuffer(buffer);
            }
            else
            {
                if (index < sizeof(buffer) - 1)
                {
                    buffer[index++] = received_char;
                    space_flag = 0;
                }
            }
        }
    }
}

void reset(){
    moveServoToAngle(4, 120);
    delayMs(100);
    moveServoToAngle(3, 90);
    delayMs(100);
    moveServoToAngle(2, 50);
    delayMs(100);
    moveServoToAngle(1, 0);
    delayMs(100);
    moveServoToAngle(0, 90);
    delayMs(100);
    moveServoToAngle(5, 45);
    delayMs(100);
}

void moveMultipleMotors(float angles[]) {
    for (int i = 0; i < 5; i++) {
        moveServoToAngle(i, angles[i]);
        delayMs(100); // Optional delay between movements
    }
    UART_TransmitString("Moved first 5 motors to given angles.\r\n");
}



void rotate(uint8_t motor_index, const char* direction) {
    float step_angle = 10.0; // degrees to move per rotation command

    if (motor_index > 5) {
        UART_TransmitString("Invalid motor index\r\n");
        return;
    }

    float current_deg = ((ui8Adjust[motor_index] - 50) * 180.0f) / 85.0f;
    float new_angle;

    if (strcmp(direction, "cw") == 0) {
        new_angle = current_deg + step_angle;
    } else if (strcmp(direction, "acw") == 0) {
        new_angle = current_deg - step_angle;
    } else {
        UART_TransmitString("Invalid direction. Use cw/acw.\r\n");
        return;
    }

    moveServoToAngle(motor_index, new_angle);
}


void pick(){
    moveServoToAngle(5, 0);
}

void place(){
    moveServoToAngle(5, 45);
}

// Control Commands Handler (basic feedback demo)
void Control_Function(const char* command)
{
    UART_TransmitString("\rBuffer: ");
    UART_TransmitString(command);
    UART_TransmitString("\n\r");

    if (strcmp(command, "hello") == 0)
    {
        UART_TransmitString("Hi there!\n\r");
    }
    else if (strcmp(command, "+") == 0)
    {
        if(ind>=5){
            ind = 5;
            UART_TransmitString("No next motor\r\n");
        }
        else{
            ind++;
            UART_TransmitString("Moving next motor\r\n");
        }
    }
    else if (strcmp(command, "-") == 0)
    {
        if(ind<=0){
            ind = 0;
            UART_TransmitString("No previous motor\r\n");
        }
        else{
            ind--;
            UART_TransmitString("Moving to previous motor\r\n");
        }

    }
    else if (strcmp(command,"status") == 0){
        printPWMAdjustValues();
    }
    else if (strcmp(command,"pick") == 0){
        pick();
    }
    else if (strcmp(command,"place") == 0){
        place();
    }
    else if (strcmp(command,"reset") == 0){
        reset();
    }
    else if (sscanf(command, "rotate acw %d", &ind) == 1){
        rotate(ind,"acw");
    }
    else if (sscanf(command, "rotate cw %d", &ind) == 1){
        rotate(ind,"cw");
    }
    if (sscanf(command, "angle set %d %d", &ind, &pwm_value) == 2){
        if (ind >= 0 && ind < 6) {
            moveServoToAngle(ind, pwm_value);
        } else {
            UART_TransmitString("Invalid motor index\r\n");
        }
    }
    else
    {
        UART_TransmitString("Unknown Command\n\r");
    }
}

void enable_irq(void)
{
    __asm ("CPSIE I\n");
}

int main(void)
{

    Init_UART();

    SysCtlClockSet(SYSCTL_SYSDIV_5|SYSCTL_USE_PLL|SYSCTL_OSC_MAIN|SYSCTL_XTAL_16MHZ); // CLOCK 40 MHZ
    SysCtlPWMClockSet(SYSCTL_PWMDIV_64); // Set the PWM clock to: CPU_CLOCK/64
    ui32PWMClock = SysCtlClockGet() / 64; // Get defined PWM clock
    ui32Load = (ui32PWMClock / PWM_FREQUENCY) - 1; // Set PWM clock frequency by dividing and subtracting 1 to count down to 0

    // Enable PWM peripherals
    SysCtlPeripheralEnable(SYSCTL_PERIPH_PWM1); // Enable PWM
    SysCtlPeripheralEnable(SYSCTL_PERIPH_PWM0);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOD); // Enable PD
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOE); // Enable PE
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOF); // Enable PF
    //SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOA); // Enable PA

    // Configure PD0 and PD1 for PWM
    GPIOPinTypePWM(GPIO_PORTD_BASE, GPIO_PIN_0); // Set PD0 as PWM pin
    GPIOPinTypePWM(GPIO_PORTD_BASE, GPIO_PIN_1); // Set PD1 as PWM pin
    GPIOPinConfigure(GPIO_PD0_M1PWM0); // Configure PD0 as M1PWM0
    GPIOPinConfigure(GPIO_PD1_M1PWM1); // Configure PD1 as M1PWM1

    // Configure PA6 and PA7 for PWM
    //GPIOPinConfigure(GPIO_PA6_M1PWM2);
    //GPIOPinTypePWM(GPIO_PORTA_BASE, GPIO_PIN_6); // Only PA6 as PWM
    //GPIOPinConfigure(GPIO_PA7_M1PWM3);
    //GPIOPinTypePWM(GPIO_PORTA_BASE, GPIO_PIN_7); // Only PA7 as PWM

    // Configure PE4 and PE5 for PWM
    GPIOPinTypePWM(GPIO_PORTE_BASE, GPIO_PIN_4 | GPIO_PIN_5);
    GPIOPinConfigure(GPIO_PE4_M0PWM4); // PE4 as M0PWM4
    GPIOPinConfigure(GPIO_PE5_M0PWM5); // PE5 as M0PWM5


    // Configure PF2 and PF3 for PWM
    GPIOPinConfigure(GPIO_PF2_M1PWM6);  // PF2 as M1PWM6
    GPIOPinTypePWM(GPIO_PORTF_BASE, GPIO_PIN_2);
    GPIOPinConfigure(GPIO_PF3_M1PWM7);  // PF3 as M1PWM7
    GPIOPinTypePWM(GPIO_PORTF_BASE, GPIO_PIN_3);


    // PWM Generator 0 - M1PWM0
    PWMGenConfigure(PWM1_BASE, PWM_GEN_0, PWM_GEN_MODE_DOWN); // Set the counter as down-counting
    PWMGenPeriodSet(PWM1_BASE, PWM_GEN_0, ui32Load); // Set the counter
    PWMOutputState(PWM1_BASE, PWM_OUT_0_BIT, true); // Set PWM Module 1 as output
    PWMGenEnable(PWM1_BASE, PWM_GEN_0); // Enable PWM generation
    // PWM Generator 0 - M1PWM1
    PWMGenConfigure(PWM1_BASE, PWM_GEN_0, PWM_GEN_MODE_DOWN | PWM_GEN_MODE_NO_SYNC);
    PWMGenPeriodSet(PWM1_BASE, PWM_GEN_0, ui32Load);
    PWMOutputState(PWM1_BASE, PWM_OUT_1_BIT, true);
    PWMGenEnable(PWM1_BASE, PWM_GEN_0);
    // PWM Generator 1 - M1PWM2, M1PWM3
    PWMGenConfigure(PWM1_BASE, PWM_GEN_1, PWM_GEN_MODE_DOWN | PWM_GEN_MODE_NO_SYNC);
    PWMGenPeriodSet(PWM1_BASE, PWM_GEN_1, ui32Load);
    PWMOutputState(PWM1_BASE, PWM_OUT_2_BIT | PWM_OUT_3_BIT, true);
    PWMGenEnable(PWM1_BASE, PWM_GEN_1);
    // PWM Generator 2 - M0PWM4, M0PWM5
    PWMGenConfigure(PWM0_BASE, PWM_GEN_2, PWM_GEN_MODE_DOWN | PWM_GEN_MODE_NO_SYNC);
    PWMGenPeriodSet(PWM0_BASE, PWM_GEN_2, ui32Load);       // Set the period for the generator
    PWMOutputState(PWM0_BASE, PWM_OUT_4_BIT | PWM_OUT_5_BIT, true); // Enable PWM outputs for M0PWM4 and M0PWM5
    PWMGenEnable(PWM0_BASE, PWM_GEN_2); // Enable PWM generator
    // PWM Generator 3 - M1PWM6, M1PWM7 (PF2, PF3)
    PWMGenConfigure(PWM1_BASE, PWM_GEN_3, PWM_GEN_MODE_DOWN | PWM_GEN_MODE_NO_SYNC);
    PWMGenPeriodSet(PWM1_BASE, PWM_GEN_3, ui32Load);
    PWMOutputState(PWM1_BASE, PWM_OUT_6_BIT | PWM_OUT_7_BIT, true); // Enable PWM6 and PWM7
    PWMGenEnable(PWM1_BASE, PWM_GEN_3);

    init_setup0();
    UART_TransmitString("=======Initialized========\r\n");
    // Configure SysTick for 1ms (80 MHz clock)
    NVIC_ST_RELOAD_R = 40000 - 1;
    NVIC_ST_CTRL_R = 7; // Enable SysTick with system clock and interrupt
    enable_irq();
    while (1);
}

void SysTick_Handler(void)
{
    /*
    if (time_ms<1000){
        time_ms += 1;
    }
    else{
        time_ms = 0;
        time_s += 1;
    }*/
}



