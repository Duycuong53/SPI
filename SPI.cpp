/******************** main.c (STM32F103 + RC522 via SPI, SPL) ********************/
#include "stm32f10x.h"
#include "stm32f10x_rcc.h"
#include "stm32f10x_gpio.h"
#include "stm32f10x_spi.h"
#include "stm32f10x_usart.h"

/* ---------------- UART helper (USART1: PA9 TX, PA10 RX @9600) ---------------- */
static void UART_Init_9600(void) {
    GPIO_InitTypeDef g;
    USART_InitTypeDef u;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_USART1, ENABLE);

    /* PA9 = TX (AF_PP) */
    g.GPIO_Pin   = GPIO_Pin_9;
    g.GPIO_Mode  = GPIO_Mode_AF_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &g);
    /* PA10 = RX (IN_FLOATING) */
    g.GPIO_Pin   = GPIO_Pin_10;
    g.GPIO_Mode  = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &g);

    u.USART_BaudRate            = 9600;
    u.USART_WordLength          = USART_WordLength_8b;
    u.USART_StopBits            = USART_StopBits_1;
    u.USART_Parity              = USART_Parity_No;
    u.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    u.USART_Mode                = USART_Mode_Tx | USART_Mode_Rx;
    USART_Init(USART1, &u);
    USART_Cmd(USART1, ENABLE);
}
static void UART_PutChar(char c) {
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET);
    USART_SendData(USART1, (uint16_t)c);
}
static void UART_Print(const char *s) { while (*s) UART_PutChar(*s++); }
static void UART_PrintHex8(uint8_t v) {
    const char* h = "0123456789ABCDEF";
    UART_PutChar('0'); UART_PutChar('x');
    UART_PutChar(h[(v>>4)&0xF]); UART_PutChar(h[v&0xF]);
}

/* ---------------- MFRC522 (RC522) – low-level definitions ---------------- */
#define RC522_CS_PORT   GPIOA
#define RC522_CS_PIN    GPIO_Pin_4
#define RC522_RST_PORT  GPIOB
#define RC522_RST_PIN   GPIO_Pin_0

#define CS_LOW()   GPIO_ResetBits(RC522_CS_PORT, RC522_CS_PIN)
#define CS_HIGH()  GPIO_SetBits(RC522_CS_PORT, RC522_CS_PIN)
#define RST_LOW()  GPIO_ResetBits(RC522_RST_PORT, RC522_RST_PIN)
#define RST_HIGH() GPIO_SetBits(RC522_RST_PORT, RC522_RST_PIN)

/* MFRC522 Registers */
#define CommandReg        0x01
#define CommIEnReg        0x02
#define DivIEnReg         0x03
#define CommIrqReg        0x04
#define DivIrqReg         0x05
#define ErrorReg          0x06
#define Status2Reg        0x08
#define FIFODataReg       0x09
#define FIFOLevelReg      0x0A
#define ControlReg        0x0C
#define BitFramingReg     0x0D
#define ModeReg           0x11
#define TxControlReg      0x14
#define TxASKReg          0x15
#define TModeReg          0x2A
#define TPrescalerReg     0x2B
#define TReloadRegH       0x2C
#define TReloadRegL       0x2D
#define VersionReg        0x37

/* MFRC522 Commands */
#define PCD_Idle          0x00
#define PCD_Mem           0x01
#define PCD_GenerateRandomID 0x02
#define PCD_CalcCRC       0x03
#define PCD_Transmit      0x04
#define PCD_NoCmdChange   0x07
#define PCD_Receive       0x08
#define PCD_Transceive    0x0C
#define PCD_SoftReset     0x0F

/* PICC commands */
#define PICC_REQIDL       0x26  /* REQA – tìm thẻ trong vùng trường */
#define PICC_ANTICOLL     0x93  /* Anti-collision, cascade level 1 */

/* Return codes */
#define MI_OK             0
#define MI_ERR            1
#define MI_NOTAGERR       2

/* ---------------- SPI1 init & xfer ---------------- */
static void SPI1_Init_Master(void) {
    GPIO_InitTypeDef g;
    SPI_InitTypeDef  s;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_SPI1 | RCC_APB2Periph_AFIO, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE); /* cho RST PB0 */

    /* SCK (PA5), MOSI (PA7): AF_PP;  MISO (PA6): IN_FLOATING */
    g.GPIO_Pin   = GPIO_Pin_5 | GPIO_Pin_7;
    g.GPIO_Mode  = GPIO_Mode_AF_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &g);

    g.GPIO_Pin   = GPIO_Pin_6;
    g.GPIO_Mode  = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &g);

    /* CS PA4: Output; RST PB0: Output */
    g.GPIO_Pin   = RC522_CS_PIN;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(RC522_CS_PORT, &g);
    GPIO_SetBits(RC522_CS_PORT, RC522_CS_PIN);

    g.GPIO_Pin   = RC522_RST_PIN;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(RC522_RST_PORT, &g);
    GPIO_SetBits(RC522_RST_PORT, RC522_RST_PIN);

    /* SPI1: Mode0, 8-bit, MSB first, Prescaler PCLK2/16 (an toàn cho đa số module) */
    s.SPI_Direction         = SPI_Direction_2Lines_FullDuplex;
    s.SPI_Mode              = SPI_Mode_Master;
    s.SPI_DataSize          = SPI_DataSize_8b;
    s.SPI_CPOL              = SPI_CPOL_Low;
    s.SPI_CPHA              = SPI_CPHA_1Edge;
    s.SPI_NSS               = SPI_NSS_Soft;
    s.SPI_BaudRatePrescaler = SPI_BaudRatePrescaler_16;
    s.SPI_FirstBit          = SPI_FirstBit_MSB;
    s.SPI_CRCPolynomial     = 7;
    SPI_Init(SPI1, &s);
    SPI_Cmd(SPI1, ENABLE);
}
static uint8_t SPI1_TxRx(uint8_t v) {
    while (SPI_I2S_GetFlagStatus(SPI1, SPI_I2S_FLAG_TXE) == RESET);
    SPI_I2S_SendData(SPI1, v);
    while (SPI_I2S_GetFlagStatus(SPI1, SPI_I2S_FLAG_RXNE) == RESET);
    return (uint8_t)SPI_I2S_ReceiveData(SPI1);
}

/* ---------------- MFRC522 register R/W ----------------
   Quy tắc địa chỉ RC522:
   - Ghi:  address<<1  & 0x7E
   - Đọc: (address<<1) | 0x80
*/
static void RC522_WriteReg(uint8_t addr, uint8_t val) {
    CS_LOW();
    SPI1_TxRx((addr << 1) & 0x7E);
    SPI1_TxRx(val);
    CS_HIGH();
}
static uint8_t RC522_ReadReg(uint8_t addr) {
    uint8_t val;
    CS_LOW();
    SPI1_TxRx(((addr << 1) & 0x7E) | 0x80);
    val = SPI1_TxRx(0x00);
    CS_HIGH();
    return val;
}
static void RC522_SetBitMask(uint8_t reg, uint8_t mask) {
    RC522_WriteReg(reg, RC522_ReadReg(reg) | mask);
}
static void RC522_ClearBitMask(uint8_t reg, uint8_t mask) {
    RC522_WriteReg(reg, RC522_ReadReg(reg) & (~mask));
}

/* ---------------- MFRC522 core helpers ---------------- */
static void RC522_Reset(void) {
    RC522_WriteReg(CommandReg, PCD_SoftReset);
    /* chờ reset xong */
    for (volatile int i=0;i<5000;i++) __NOP();
}
static void RC522_AntennaOn(void) {
    uint8_t v = RC522_ReadReg(TxControlReg);
    if ((v & 0x03) == 0) RC522_SetBitMask(TxControlReg, 0x03);
}
static void RC522_Init(void) {
    RST_HIGH();                   /* nếu dùng RST cứng */
    RC522_Reset();

    /* Timer: TAuto=1; TPrescaler & Reload ~ 24ms */
    RC522_WriteReg(TModeReg,       0x8D);  // TAuto=1; TPrescaler_Hi
    RC522_WriteReg(TPrescalerReg,  0x3E);
    RC522_WriteReg(TReloadRegL,    30);
    RC522_WriteReg(TReloadRegH,    0);

    RC522_WriteReg(TxASKReg,       0x40);  // 100% ASK
    RC522_WriteReg(ModeReg,        0x3D);  // CRC preset 0x6363

    RC522_AntennaOn();
}

/* Gửi/nhận khung dữ liệu với PICC qua RC522 */
static uint8_t RC522_ToCard(uint8_t command,
                            uint8_t *sendData, uint8_t sendLen,
                            uint8_t *backData, uint16_t *backBits)
{
    uint8_t irqEn=0, waitIRq=0, n, lastBits;
    switch (command) {
        case PCD_Transceive:
            irqEn  = 0x77;   // TX/RX/idle IRQ enable
            waitIRq= 0x30;   // RX/TX done
            break;
        default:
            break;
    }

    RC522_WriteReg(CommIrqReg, 0x7F);         // clear all IRQ
    RC522_SetBitMask(FIFOLevelReg, 0x80);     // flush FIFO
    RC522_WriteReg(CommandReg, PCD_Idle);

    // đổ dữ liệu vào FIFO
    for (uint8_t i=0;i<sendLen;i++) RC522_WriteReg(FIFODataReg, sendData[i]);

    RC522_WriteReg(CommandReg, command);
    if (command == PCD_Transceive) RC522_SetBitMask(BitFramingReg, 0x80); // StartSend=1

    // chờ hoàn tất hoặc timeout
    uint16_t i = 2000;
    do {
        n = RC522_ReadReg(CommIrqReg);
        i--;
    } while ((i!=0) && !(n & 0x01) && !(n & waitIRq));
    RC522_ClearBitMask(BitFramingReg, 0x80);

    if (i == 0) return MI_ERR;

    // kiểm tra lỗi
    if (RC522_ReadReg(ErrorReg) & 0x1B) return MI_ERR;

    // đọc dữ liệu nhận
    if (backData && backBits) {
        uint8_t fifoLevel = RC522_ReadReg(FIFOLevelReg);
        lastBits = RC522_ReadReg(ControlReg) & 0x07;
        *backBits = (lastBits) ? ((fifoLevel-1)*8 + lastBits) : (fifoLevel*8);

        for (uint8_t j=0; j<fifoLevel; j++) backData[j] = RC522_ReadReg(FIFODataReg);
    }
    return MI_OK;
}

/* REQA (tìm thẻ) */
static uint8_t RC522_Request(uint8_t reqMode, uint8_t *ATQA_bits) {
    RC522_WriteReg(BitFramingReg, 0x07); // 7 bits
    uint8_t buf[1] = { reqMode };
    uint16_t backBits = 0;
    uint8_t status = RC522_ToCard(PCD_Transceive, buf, 1, ATQA_bits, &backBits);
    if ((status != MI_OK) || (backBits != 0x10)) return MI_ERR;
    return MI_OK;
}

/* Anti-collision – đọc UID 4 byte (MIFARE Classic) */
static uint8_t RC522_Anticoll(uint8_t *uid) {
    RC522_WriteReg(BitFramingReg, 0x00); // 8 bits
    uint8_t buf[2] = { PICC_ANTICOLL, 0x20 };
    uint16_t backBits = 0;
    uint8_t status = RC522_ToCard(PCD_Transceive, buf, 2, uid, &backBits);
    if (status != MI_OK || backBits != 40) return MI_ERR; // 5 bytes (40 bits)
    // simple BCC check (XOR of first 4)
    if ((uid[0]^uid[1]^uid[2]^uid[3]) != uid[4]) return MI_ERR;
    return MI_OK;
}

/* ---------------- Simple delay (busy wait) ---------------- */
static void delay_ms(uint32_t ms){
    for(uint32_t i=0;i<ms;i++)
        for(volatile uint32_t j=0;j<0x2AFF;j++) __NOP();
}

/* -------------------------------- MAIN -------------------------------- */
int main(void) {
    SystemInit();
    UART_Init_9600();
    SPI1_Init_Master();
    UART_Print("\r\n[RC522 SPI Demo]\r\n");

    RC522_Init();
    uint8_t ver = RC522_ReadReg(VersionReg);
    UART_Print("RC522 VersionReg = ");
    UART_PrintHex8(ver);
    UART_Print("\r\nBring a card close to the antenna...\r\n");

    uint8_t atqa[2], uid[5];

    while (1) {
        if (RC522_Request(PICC_REQIDL, atqa) == MI_OK) {
            if (RC522_Anticoll(uid) == MI_OK) {
                UART_Print("Card UID: ");
                UART_PrintHex8(uid[0]); UART_Print(" ");
                UART_PrintHex8(uid[1]); UART_Print(" ");
                UART_PrintHex8(uid[2]); UART_Print(" ");
                UART_PrintHex8(uid[3]); UART_Print("\r\n");
            }
        }
        delay_ms(200);
    }
}
