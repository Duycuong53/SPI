/******************** main.c (Keil C, SPL) ********************/
#include "stm32f10x.h"
#include "stm32f10x_rcc.h"
#include "stm32f10x_gpio.h"
#include "stm32f10x_spi.h"
#include "stm32f10x_usart.h"

/* ================== UART (USART1) ================== */
static void GPIO_Config_UART(void) {
    GPIO_InitTypeDef gpio;
    /* PA9 (TX) AF_PP, PA10 (RX) IN_FLOATING */
    gpio.GPIO_Pin   = GPIO_Pin_9;
    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &gpio);

    gpio.GPIO_Pin   = GPIO_Pin_10;
    gpio.GPIO_Mode  = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &gpio);
}

static void USART1_Config_9600(void) {
    USART_InitTypeDef us;
    us.USART_BaudRate            = 9600;
    us.USART_WordLength          = USART_WordLength_8b;
    us.USART_StopBits            = USART_StopBits_1;
    us.USART_Parity              = USART_Parity_No;
    us.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    us.USART_Mode                = USART_Mode_Tx | USART_Mode_Rx;
    USART_Init(USART1, &us);
    USART_Cmd(USART1, ENABLE);
}

static void UART_SendChar(char c) {
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET);
    USART_SendData(USART1, (uint16_t)c);
}

static void UART_SendString(const char *s) {
    while (*s) UART_SendChar(*s++);
}

static void UART_SendHex8(uint8_t v) {
    const char *hex = "0123456789ABCDEF";
    UART_SendChar('0'); UART_SendChar('x');
    UART_SendChar(hex[(v >> 4) & 0x0F]);
    UART_SendChar(hex[v & 0x0F]);
}

/* ================== SPI1 (Master) ==================
   Pins (SPI1):
   - PA5: SCK  (AF_PP)
   - PA6: MISO (Input Floating)
   - PA7: MOSI (AF_PP)
   - PA4: CS   (GPIO Out, ði?u khi?n th? công)
   Mode: CPOL=0, CPHA=0 (SPI Mode 0), 8-bit, MSB first
   BaudRatePrescaler ch?n v?a ph?i ð? h?u h?t module ð?c ðý?c (PCLK2/16).
*/
#define SPI1_CS_PORT   GPIOA
#define SPI1_CS_PIN    GPIO_Pin_4

static void GPIO_Config_SPI1(void) {
    GPIO_InitTypeDef gpio;

  
    gpio.GPIO_Pin   = GPIO_Pin_5 | GPIO_Pin_7;
    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &gpio);

  
    gpio.GPIO_Pin   = GPIO_Pin_6;
    gpio.GPIO_Mode  = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &gpio);

  
    gpio.GPIO_Pin   = SPI1_CS_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(SPI1_CS_PORT, &gpio);

  
    GPIO_SetBits(SPI1_CS_PORT, SPI1_CS_PIN);
}

static void SPI1_Config_Master(void) {
    SPI_InitTypeDef sp;

    sp.SPI_Direction         = SPI_Direction_2Lines_FullDuplex;
    sp.SPI_Mode              = SPI_Mode_Master;
    sp.SPI_DataSize          = SPI_DataSize_8b;
    sp.SPI_CPOL              = SPI_CPOL_Low;     
    sp.SPI_CPHA              = SPI_CPHA_1Edge;   
    sp.SPI_NSS               = SPI_NSS_Soft;    
    sp.SPI_BaudRatePrescaler = SPI_BaudRatePrescaler_16; // PCLK2/16 (an toàn)
    sp.SPI_FirstBit          = SPI_FirstBit_MSB;
    sp.SPI_CRCPolynomial     = 7;
    SPI_Init(SPI1, &sp);

    SPI_Cmd(SPI1, ENABLE);
}


static uint8_t SPI1_Transfer_Byte(uint8_t tx) {
   
    while (SPI_I2S_GetFlagStatus(SPI1, SPI_I2S_FLAG_TXE) == RESET);
    SPI_I2S_SendData(SPI1, tx);

   
    while (SPI_I2S_GetFlagStatus(SPI1, SPI_I2S_FLAG_RXNE) == RESET);
    return (uint8_t)SPI_I2S_ReceiveData(SPI1);
}


static uint8_t SPI1_Transaction_1B(uint8_t tx) {

    GPIO_ResetBits(SPI1_CS_PORT, SPI1_CS_PIN);

 
    uint8_t rx = SPI1_Transfer_Byte(tx);

  
    while (SPI_I2S_GetFlagStatus(SPI1, SPI_I2S_FLAG_BSY) == SET);
    GPIO_SetBits(SPI1_CS_PORT, SPI1_CS_PIN);

    return rx;
}

/* ================== MAIN ================== */
int main(void) {
    SystemInit();


    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA |
                           RCC_APB2Periph_AFIO  |
                           RCC_APB2Periph_USART1|
                           RCC_APB2Periph_SPI1, ENABLE);

  
    GPIO_Config_UART();
    USART1_Config_9600();
    UART_SendString("\r\n--- SPI Master Demo ---\r\n");

 
    GPIO_Config_SPI1();
    SPI1_Config_Master();

   

    uint8_t tx = 0x9F;
    uint8_t rx = SPI1_Transaction_1B(tx);

    UART_SendString("Sent: ");
    UART_SendHex8(tx);
    UART_SendString(", Received: ");
    UART_SendHex8(rx);
    UART_SendString("\r\n");

 
    while (1) {
       
        tx = 0x55;
        rx = SPI1_Transaction_1B(tx);
        UART_SendString("TX=");
        UART_SendHex8(tx);
        UART_SendString(" RX=");
        UART_SendHex8(rx);
        UART_SendString("\r\n");

       
        for (volatile uint32_t i=0;i<500;i++){
            for (volatile uint32_t j=0;j<0x2AFF;j++) { __NOP(); }
        }
    }
}

