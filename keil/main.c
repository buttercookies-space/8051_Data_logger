#include <reg51.h>

// I2C Pins
sbit SDA = P2^0;
sbit SCL = P2^1;

// SPI Pins
sbit SPI_MOSI = P1^0;
sbit SPI_CLK  = P1^1;
sbit SPI_CS   = P1^2;

void delay_ms(unsigned int ms) {
    unsigned int i, j;
    for(i = 0; i < ms; i++)
        for(j = 0; j < 112; j++);
}

// --- UART (For ESP8266 HTTP AT Commands) ---
void UART_Init() {
    TMOD |= 0x20; // Timer 1 Mode 2
    TH1 = 0xFD;   // 9600 Baud @ 11.0592MHz
    SCON = 0x50;
    TR1 = 1;
}

void UART_SendString(char *str) {
    while(*str) {
        SBUF = *str++;
        while(TI == 0);
        TI = 0;
    }
}

void UART_SendNumber(unsigned char num) {
    if (num >= 100) {
        UART_SendString("1");
        num %= 100;
    }
    SBUF = (num / 10) + '0';
    while(TI == 0); TI = 0;
    SBUF = (num % 10) + '0';
    while(TI == 0); TI = 0;
}

// --- SPI (For MAX7219 Display) ---
void SPI_Write(unsigned char reg, unsigned char dat) {
    unsigned char i;
    SPI_CS = 0;
    for(i = 0; i < 8; i++) {
        SPI_MOSI = (reg & 0x80) ? 1 : 0;
        SPI_CLK = 1; SPI_CLK = 0;
        reg <<= 1;
    }
    for(i = 0; i < 8; i++) {
        SPI_MOSI = (dat & 0x80) ? 1 : 0;
        SPI_CLK = 1; SPI_CLK = 0;
        dat <<= 1;
    }
    SPI_CS = 1;
}

void MAX7219_Init() {
    SPI_Write(0x09, 0xFF); // Decode mode for all digits
    SPI_Write(0x0A, 0x0F); // Max brightness
    SPI_Write(0x0B, 0x01); // Scan limit: 2 digits
    SPI_Write(0x0C, 0x01); // Normal operation
}

// --- I2C (For DS1621 Temperature Sensor) ---
void I2C_Start() { SDA = 1; SCL = 1; SDA = 0; SCL = 0; }
void I2C_Stop()  { SDA = 0; SCL = 1; SDA = 1; }

void I2C_Write(unsigned char dat) {
    unsigned char i;
    for(i = 0; i < 8; i++) {
        SDA = (dat & 0x80) ? 1 : 0;
        SCL = 1; SCL = 0;
        dat <<= 1;
    }
    SDA = 1; SCL = 1; SCL = 0; // ACK clock
}

unsigned char I2C_Read_NACK() {
    unsigned char i, dat = 0;
    SDA = 1;
    for(i = 0; i < 8; i++) {
        dat <<= 1;
        SCL = 1;
        if(SDA) dat |= 1;
        SCL = 0;
    }
    SDA = 1; SCL = 1; SCL = 0; // NACK clock
    return dat;
}

void DS1621_Init() {
    I2C_Start();
    I2C_Write(0x90); // DS1621 Write Address
    I2C_Write(0xEE); // Start Temperature Conversion
    I2C_Stop();
}

unsigned char DS1621_ReadTemp() {
    unsigned char temp;
    I2C_Start();
    I2C_Write(0x90); // Write Address
    I2C_Write(0xAA); // Read Temperature Command
    I2C_Start();     // Repeated Start
    I2C_Write(0x91); // Read Address
    temp = I2C_Read_NACK();
    I2C_Stop();
    return temp;
}

// --- HTTP Payload Builder (Zero Extra RAM) ---
void Send_HTTP_Request(unsigned char temp) {
    UART_SendString("AT+CIPSTART=\"TCP\",\"https://thingspeak.com\",80\r\n");
    delay_ms(200);
    
    // Payload length is 41 bytes for 2-digit temp (42 if temp >= 100)
    if (temp >= 100)
        UART_SendString("AT+CIPSEND=42\r\n");
    else
        UART_SendString("AT+CIPSEND=41\r\n");
    delay_ms(100);
    
    UART_SendString("GET /update?api_key=DEMO123&field1=");
    UART_SendNumber(temp);
    UART_SendString("\r\n");
}

void main() {
    unsigned char temp;
    UART_Init();
    MAX7219_Init();
    DS1621_Init();
    
    while(1) {
        temp = DS1621_ReadTemp();         // 1. I2C Read
        SPI_Write(0x01, temp % 10);       // 2. SPI Display Ones
        SPI_Write(0x02, temp / 10);       // 2. SPI Display Tens
        Send_HTTP_Request(temp);          // 3. HTTP Transmit
        delay_ms(1000);
    }
}
