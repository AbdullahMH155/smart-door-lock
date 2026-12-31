#include <xc.h>
#include <stdint.h>
#include <stdbool.h>

#define _XTAL_FREQ 8000000UL

//==================== CONFIG BITS (PIC18F4580 / HS 8MHz) ====================
// CONFIG1H
#pragma config OSC = HS
#pragma config FCMEN = OFF
#pragma config IESO = OFF
// CONFIG2L
#pragma config PWRT = OFF
#pragma config BOREN = BOHW
#pragma config BORV = 3
// CONFIG2H
#pragma config WDT = OFF
#pragma config WDTPS = 32768
// CONFIG3H
#pragma config PBADEN = OFF
#pragma config LPT1OSC = OFF
#pragma config MCLRE = ON
// CONFIG4L
#pragma config STVREN = ON
#pragma config LVP = OFF
#pragma config BBSIZ = 1024
#pragma config XINST = OFF
// CONFIG5L
#pragma config CP0 = OFF
#pragma config CP1 = OFF
#pragma config CP2 = OFF
#pragma config CP3 = OFF
// CONFIG5H
#pragma config CPB = OFF
#pragma config CPD = OFF
// CONFIG6L
#pragma config WRT0 = OFF
#pragma config WRT1 = OFF
#pragma config WRT2 = OFF
#pragma config WRT3 = OFF
// CONFIG6H
#pragma config WRTC = OFF
#pragma config WRTB = OFF
#pragma config WRTD = OFF
// CONFIG7L
#pragma config EBTR0 = OFF
#pragma config EBTR1 = OFF
#pragma config EBTR2 = OFF
#pragma config EBTR3 = OFF
// CONFIG7H
#pragma config EBTRB = OFF
//=============================================================================

//==================== LCD 16x2 (4-bit) on RD0..RD5 ====================
#define LCD_RS_LAT   LATDbits.LATD0
#define LCD_EN_LAT   LATDbits.LATD1
#define LCD_D4_LAT   LATDbits.LATD2
#define LCD_D5_LAT   LATDbits.LATD3
#define LCD_D6_LAT   LATDbits.LATD4
#define LCD_D7_LAT   LATDbits.LATD5

#define LCD_RS_TRIS  TRISDbits.TRISD0
#define LCD_EN_TRIS  TRISDbits.TRISD1
#define LCD_D4_TRIS  TRISDbits.TRISD2
#define LCD_D5_TRIS  TRISDbits.TRISD3
#define LCD_D6_TRIS  TRISDbits.TRISD4
#define LCD_D7_TRIS  TRISDbits.TRISD5

//==================== SERVO on RC2 (Timer1 100us tick) ====================
#define SERVO_LAT   LATCbits.LATC2
#define SERVO_TRIS  TRISCbits.TRISC2

#define SERVO_OPEN_US   1800
#define SERVO_CLOSE_US  900
#define SERVO_TICK_US   100

//==================== PASSWORD ====================
#define PASS_LEN 4
static const char PASS[PASS_LEN+1] = "1234";

//==================== RC522 RFID ====================
// SPI: SCK=RC3, MISO=RC4, MOSI=RC5
#define RC522_CS_LAT   LATAbits.LATA5
#define RC522_CS_TRIS  TRISAbits.TRISA5
#define RC522_RST_LAT  LATAbits.LATA4
#define RC522_RST_TRIS TRISAbits.TRISA4

//==================== RTC DS3231 Soft I2C (RA0/RA1) ====================
#define DS3231_ADDR 0x68

#define I2C_SCL_TRIS TRISAbits.TRISA0
#define I2C_SDA_TRIS TRISAbits.TRISA1
#define I2C_SCL_PORT PORTAbits.RA0
#define I2C_SDA_PORT PORTAbits.RA1
#define I2C_SCL_LAT  LATAbits.LATA0
#define I2C_SDA_LAT  LATAbits.LATA1

//==================== UART (ESP32) on RC6/RC7 ====================
#define BAUDRATE 9600UL
#define SPBRG_VAL ((uint8_t)((_XTAL_FREQ/64/BAUDRATE) - 1))

//==================== LCD funcs ====================
static void lcd_pulse_en(void){
    LCD_EN_LAT = 1; __delay_us(2);
    LCD_EN_LAT = 0; __delay_us(50);
}
static void lcd_write4(uint8_t n){
    LCD_D4_LAT = (n>>0)&1;
    LCD_D5_LAT = (n>>1)&1;
    LCD_D6_LAT = (n>>2)&1;
    LCD_D7_LAT = (n>>3)&1;
    lcd_pulse_en();
}
static void lcd_cmd(uint8_t c){
    LCD_RS_LAT = 0;
    lcd_write4(c>>4);
    lcd_write4(c & 0x0F);
    if(c==0x01 || c==0x02) __delay_ms(2);
}
static void lcd_data(uint8_t d){
    LCD_RS_LAT = 1;
    lcd_write4(d>>4);
    lcd_write4(d & 0x0F);
}
static void lcd_init(void){
    LCD_RS_TRIS=0; LCD_EN_TRIS=0;
    LCD_D4_TRIS=0; LCD_D5_TRIS=0; LCD_D6_TRIS=0; LCD_D7_TRIS=0;

    LCD_RS_LAT=0; LCD_EN_LAT=0;
    __delay_ms(20);

    lcd_write4(0x03); __delay_ms(5);
    lcd_write4(0x03); __delay_us(200);
    lcd_write4(0x03); __delay_us(200);
    lcd_write4(0x02); __delay_us(200);

    lcd_cmd(0x28);
    lcd_cmd(0x0C);
    lcd_cmd(0x06);
    lcd_cmd(0x01);
}
static void lcd_goto(uint8_t row, uint8_t col){
    uint8_t a = (row==1)?0x80:0xC0;
    a += (col-1);
    lcd_cmd(a);
}
static void lcd_puts(const char *s){
    while(*s) lcd_data((uint8_t)*s++);
}
static void lcd_clear(void){ lcd_cmd(0x01); }
static void lcd_msg(const char *l1, const char *l2){
    lcd_clear();
    lcd_goto(1,1); lcd_puts(l1);
    lcd_goto(2,1); lcd_puts(l2);
}

//==================== Keypad 4x3 ====================
static const char keymap[4][3] = {
    {'1','2','3'},
    {'4','5','6'},
    {'7','8','9'},
    {'*','0','#'}
};
static char keypad_getkey(void){
    for(uint8_t r=0;r<4;r++){
        LATB = (LATB & 0xF0) | 0x0F;        // rows high
        LATB &= (uint8_t)~(1u<<r);          // one row low
        __delay_us(80);

        if(!PORTBbits.RB4){ while(!PORTBbits.RB4){} __delay_ms(20); return keymap[r][0]; }
        if(!PORTBbits.RB5){ while(!PORTBbits.RB5){} __delay_ms(20); return keymap[r][1]; }
        if(!PORTBbits.RB6){ while(!PORTBbits.RB6){} __delay_ms(20); return keymap[r][2]; }
    }
    return 0;
}

//==================== Servo Timer1 (100us tick; enabled only during move) ====================
volatile uint16_t servo_tick = 0;
volatile uint8_t  servo_high_ticks = 9;

static void timer1_reload_100us(void){
    // 8MHz -> Fosc/4=2MHz -> 0.5us per tick
    // 100us => 200 counts -> preload = 65536-200 = 0xFF38
    TMR1H = 0xFF;
    TMR1L = 0x38;
}
static void servo_timer_start(void){
    servo_tick = 0;
    PIR1bits.TMR1IF = 0;
    timer1_reload_100us();

    T1CON = 0x01;             // ON, internal, 1:1
    PIE1bits.TMR1IE = 1;
    INTCONbits.PEIE = 1;
    INTCONbits.GIE  = 1;
}
static void servo_timer_stop(void){
    PIE1bits.TMR1IE = 0;
    T1CONbits.TMR1ON = 0;
    SERVO_LAT = 0;
}
void __interrupt() isr(void){
    if(PIR1bits.TMR1IF){
        PIR1bits.TMR1IF = 0;
        timer1_reload_100us();

        servo_tick++;
        if(servo_tick == 1) SERVO_LAT = 1;

        if(servo_tick >= (uint16_t)servo_high_ticks){
            SERVO_LAT = 0;
        }

        if(servo_tick >= 200){ // 20ms
            servo_tick = 0;
        }
    }
}

//==================== SPI (MSSP) ====================
static void spi_init(void){
    TRISCbits.TRISC3 = 0; // SCK
    TRISCbits.TRISC4 = 1; // SDI (MISO)
    TRISCbits.TRISC5 = 0; // SDO (MOSI)
    SSPSTAT = 0x40;       // CKE=1
    SSPCON1 = 0x21;       // SSPEN=1, Master Fosc/16
}
static uint8_t spi_txrx(uint8_t v){
    SSPBUF = v;
    while(!SSPSTATbits.BF);
    return SSPBUF;
}

//==================== MFRC522 minimal ====================
#define CommandReg       0x01
#define ComIEnReg        0x02
#define ComIrqReg        0x04
#define ErrorReg         0x06
#define FIFODataReg      0x09
#define FIFOLevelReg     0x0A
#define ControlReg       0x0C
#define BitFramingReg    0x0D
#define ModeReg          0x11
#define TxControlReg     0x14
#define TxASKReg         0x15
#define TModeReg         0x2A
#define TPrescalerReg    0x2B
#define TReloadRegH      0x2C
#define TReloadRegL      0x2D

#define PCD_IDLE         0x00
#define PCD_TRANSCEIVE   0x0C
#define PCD_RESETPHASE   0x0F

#define PICC_REQIDL      0x26
#define PICC_ANTICOLL    0x93

static inline void rc522_cs_low(void){  RC522_CS_LAT = 0; }
static inline void rc522_cs_high(void){ RC522_CS_LAT = 1; }

static void rc522_writeReg(uint8_t addr, uint8_t val){
    rc522_cs_low();
    spi_txrx((addr<<1) & 0x7E);
    spi_txrx(val);
    rc522_cs_high();
}
static uint8_t rc522_readReg(uint8_t addr){
    rc522_cs_low();
    spi_txrx(((addr<<1)&0x7E) | 0x80);
    uint8_t v = spi_txrx(0x00);
    rc522_cs_high();
    return v;
}
static void rc522_setBitMask(uint8_t reg, uint8_t mask){
    rc522_writeReg(reg, rc522_readReg(reg) | mask);
}
static void rc522_clearBitMask(uint8_t reg, uint8_t mask){
    rc522_writeReg(reg, rc522_readReg(reg) & (uint8_t)(~mask));
}
static void rc522_antennaOn(void){
    uint8_t v = rc522_readReg(TxControlReg);
    if(!(v & 0x03)) rc522_setBitMask(TxControlReg, 0x03);
}
static void rc522_reset(void){
    RC522_RST_LAT = 0; __delay_ms(5);
    RC522_RST_LAT = 1; __delay_ms(5);
    rc522_writeReg(CommandReg, PCD_RESETPHASE);
    __delay_ms(50);
}
static void rc522_init(void){
    rc522_reset();
    rc522_writeReg(TModeReg, 0x8D);
    rc522_writeReg(TPrescalerReg, 0x3E);
    rc522_writeReg(TReloadRegL, 30);
    rc522_writeReg(TReloadRegH, 0);
    rc522_writeReg(TxASKReg, 0x40);
    rc522_writeReg(ModeReg, 0x3D);
    rc522_antennaOn();
}
static uint8_t rc522_toCard(uint8_t command,
                            uint8_t *sendData, uint8_t sendLen,
                            uint8_t *backData, uint16_t *backLenBits){
    uint8_t irqEn=0, waitIRq=0;
    uint8_t n, lastBits;
    uint16_t i;

    if(command == PCD_TRANSCEIVE){ irqEn=0x77; waitIRq=0x30; }

    rc522_writeReg(ComIEnReg, irqEn | 0x80);
    rc522_clearBitMask(ComIrqReg, 0x80);
    rc522_setBitMask(FIFOLevelReg, 0x80);
    rc522_writeReg(CommandReg, PCD_IDLE);

    for(i=0;i<sendLen;i++) rc522_writeReg(FIFODataReg, sendData[i]);

    rc522_writeReg(CommandReg, command);
    if(command == PCD_TRANSCEIVE) rc522_setBitMask(BitFramingReg, 0x80);

    i = 2000;
    do{
        n = rc522_readReg(ComIrqReg);
        i--;
    }while(i && !(n & 0x01) && !(n & waitIRq));

    rc522_clearBitMask(BitFramingReg, 0x80);
    if(i==0) return 2;
    if(rc522_readReg(ErrorReg) & 0x1B) return 3;

    if(n & waitIRq){
        n = rc522_readReg(FIFOLevelReg);
        lastBits = rc522_readReg(ControlReg) & 0x07;
        *backLenBits = lastBits ? (uint16_t)((n-1)*8 + lastBits) : (uint16_t)(n*8);

        for(i=0;i<n;i++) backData[i] = rc522_readReg(FIFODataReg);
        return 0;
    }
    return 4;
}
static uint8_t rc522_request(uint8_t reqMode, uint8_t *tagType){
    uint16_t backBits;
    uint8_t buf[1];
    rc522_writeReg(BitFramingReg, 0x07);
    buf[0]=reqMode;
    uint8_t st = rc522_toCard(PCD_TRANSCEIVE, buf, 1, tagType, &backBits);
    if(st!=0 || backBits!=0x10) return 1;
    return 0;
}
static uint8_t rc522_anticoll(uint8_t *serNum5){
    uint16_t backBits;
    uint8_t buf[2];
    rc522_writeReg(BitFramingReg, 0x00);
    buf[0]=PICC_ANTICOLL; buf[1]=0x20;
    uint8_t st = rc522_toCard(PCD_TRANSCEIVE, buf, 2, serNum5, &backBits);
    if(st!=0) return 1;

    uint8_t chk=0;
    for(uint8_t i=0;i<4;i++) chk ^= serNum5[i];
    if(chk != serNum5[4]) return 2;
    return 0;
}

//==================== Soft I2C for DS3231 ====================
static void i2c_delay(void){ __delay_us(5); }

static void i2c_scl_high(void){ I2C_SCL_TRIS = 1; }
static void i2c_scl_low(void){  I2C_SCL_TRIS = 0; I2C_SCL_LAT = 0; }

static void i2c_sda_high(void){ I2C_SDA_TRIS = 1; }
static void i2c_sda_low(void){  I2C_SDA_TRIS = 0; I2C_SDA_LAT = 0; }

static void i2c_start(void){
    i2c_sda_high(); i2c_scl_high(); i2c_delay();
    i2c_sda_low();  i2c_delay();
    i2c_scl_low();  i2c_delay();
}
static void i2c_stop(void){
    i2c_sda_low();  i2c_delay();
    i2c_scl_high(); i2c_delay();
    i2c_sda_high(); i2c_delay();
}
static bool i2c_write(uint8_t data){
    for(uint8_t i=0;i<8;i++){
        (data & 0x80) ? i2c_sda_high() : i2c_sda_low();
        i2c_delay();
        i2c_scl_high(); i2c_delay();
        i2c_scl_low();  i2c_delay();
        data <<= 1;
    }
    i2c_sda_high(); i2c_delay();
    i2c_scl_high(); i2c_delay();
    bool ack = (I2C_SDA_PORT == 0);
    i2c_scl_low(); i2c_delay();
    return ack;
}
static uint8_t i2c_read(bool ack){
    uint8_t data=0;
    i2c_sda_high();
    for(uint8_t i=0;i<8;i++){
        data <<= 1;
        i2c_scl_high(); i2c_delay();
        if(I2C_SDA_PORT) data |= 1;
        i2c_scl_low(); i2c_delay();
    }
    ack ? i2c_sda_low() : i2c_sda_high();
    i2c_delay();
    i2c_scl_high(); i2c_delay();
    i2c_scl_low();  i2c_delay();
    i2c_sda_high();
    return data;
}
static uint8_t bcd2dec(uint8_t x){
    return (uint8_t)(((x >> 4) * 10) + (x & 0x0F));
}
static uint8_t dec2bcd(uint8_t x){
    return (uint8_t)(((x / 10) << 4) | (x % 10));
}
static void ds3231_read_hms(uint8_t *hh, uint8_t *mm, uint8_t *ss){
    i2c_start();
    i2c_write((DS3231_ADDR<<1) | 0);
    i2c_write(0x00);
    i2c_start();
    i2c_write((DS3231_ADDR<<1) | 1);
    uint8_t s = i2c_read(true);
    uint8_t m = i2c_read(true);
    uint8_t h = i2c_read(false);
    i2c_stop();

    s &= 0x7F;
    h &= 0x3F;
    *ss = bcd2dec(s);
    *mm = bcd2dec(m);
    *hh = bcd2dec(h);
}
static void ds3231_set_hms(uint8_t hh, uint8_t mm, uint8_t ss){
    i2c_start();
    i2c_write((DS3231_ADDR<<1) | 0);
    i2c_write(0x00);
    i2c_write(dec2bcd(ss) & 0x7F);
    i2c_write(dec2bcd(mm));
    i2c_write(dec2bcd(hh) & 0x3F);
    i2c_stop();
}

//==================== UART (ESP32) ====================
static void uart_init(void){
    TRISCbits.TRISC6 = 1; // TX
    TRISCbits.TRISC7 = 1; // RX

    TXSTAbits.SYNC = 0;
    TXSTAbits.BRGH = 0;
    BAUDCONbits.BRG16 = 0;
    SPBRG = SPBRG_VAL;

    RCSTAbits.SPEN = 1;
    RCSTAbits.CREN = 1;
    TXSTAbits.TXEN = 1;
}
static uint8_t uart_available(void){
    return PIR1bits.RCIF ? 1 : 0;
}
static char uart_read_char(void){
    if(RCSTAbits.OERR){
        RCSTAbits.CREN = 0;
        RCSTAbits.CREN = 1;
    }
    return RCREG;
}
static void uart_write_char(char c){
    while(!PIR1bits.TXIF);
    TXREG = c;
}
static void uart_write_str(const char *s){
    while(*s) uart_write_char(*s++);
}
static uint8_t uart_readline(char *buf, uint8_t maxLen){
    static uint8_t idx = 0;
    while(uart_available()){
        char c = uart_read_char();
        if(c=='\r') continue;

        if(c=='\n'){
            buf[idx] = 0;
            idx = 0;
            return 1;
        }
        if(idx < (maxLen-1)){
            buf[idx++] = c;
        }else{
            idx = 0;
        }
    }
    return 0;
}

//==================== App logic ====================
static uint8_t pass_ok(const char *b){
    for(uint8_t i=0;i<PASS_LEN;i++){
        if(b[i] != PASS[i]) return 0;
    }
    return 1;
}
// The card that opens the door. Put your own card's UID here.
static uint8_t uid_allowed(uint8_t *uid5){
    if(uid5[0]==0xDE && uid5[1]==0xAD && uid5[2]==0xBE && uid5[3]==0xEF) return 1;
    return 0;
}
static void lcd_print_time(uint8_t hh, uint8_t mm, uint8_t ss){
    lcd_goto(1,1); lcd_puts("TIME ");
    lcd_data((hh/10)+'0'); lcd_data((hh%10)+'0'); lcd_data(':');
    lcd_data((mm/10)+'0'); lcd_data((mm%10)+'0'); lcd_data(':');
    lcd_data((ss/10)+'0'); lcd_data((ss%10)+'0');
    lcd_puts("   ");
}
static void ui_idle_draw_static_once(void){
    lcd_clear();
    lcd_goto(2,1); lcd_puts("RFID/#PASS WEB");
}
static void door_open_close(void){
    servo_timer_start();

    servo_high_ticks = (uint8_t)(SERVO_OPEN_US / SERVO_TICK_US);   // 18
    lcd_msg("ACCESS GRANTED","DOOR OPEN...");
    __delay_ms(1500);

    servo_high_ticks = (uint8_t)(SERVO_CLOSE_US / SERVO_TICK_US);  // 9
    lcd_msg("DOOR","CLOSED");
    __delay_ms(1500);

    servo_timer_stop();
    __delay_ms(200);
}
static void door_close_only(void){
    servo_timer_start();
    servo_high_ticks = (uint8_t)(SERVO_CLOSE_US / SERVO_TICK_US);
    __delay_ms(1200);
    servo_timer_stop();
}

//==================== MAIN ====================
int main(void){
    ADCON1 = 0x0F;
    CMCON  = 0x07;

    // LCD
    TRISD = 0x00;
    lcd_init();

    // Keypad
    TRISB = 0xF0;      // RB0..RB3 out, RB4..RB7 in
    LATB  = 0x0F;      // rows high
    INTCON2bits.RBPU = 0;

    // Servo + SPI pins
    TRISC = 0x00;
    SERVO_TRIS = 0;
    SERVO_LAT  = 0;

    // RC522 pins
    RC522_CS_TRIS  = 0;
    RC522_RST_TRIS = 0;
    RC522_CS_LAT   = 1;
    RC522_RST_LAT  = 1;

    // I2C pins released (the bus needs 4.7k pull-ups)
    I2C_SCL_TRIS = 1;
    I2C_SDA_TRIS = 1;

    // Init SPI + RFID
    spi_init();
    rc522_init();

    // Init UART (ESP32)
    uart_init();

    ui_idle_draw_static_once();

    //==================== Set the clock once ====================
    // Uncomment the line below with the current time, program the PIC,
    // then comment it out again and program it a second time.
    //ds3231_set_hms(20, 9, 0);
    //=============================================================

    uint8_t passMode = 0;
    char passBuf[PASS_LEN];
    uint8_t passIdx = 0;

    uint8_t tagType[2];
    uint8_t uid[5];

    uint8_t hh=0, mm=0, ss=0;

    while(1){
        // ---- RTC time update (only in idle) ----
        if(!passMode){
            ds3231_read_hms(&hh,&mm,&ss);
            lcd_print_time(hh,mm,ss);
        }

        // ---- UART commands from ESP32: 1=open, 0=close ----
        char line[10];
        if(uart_readline(line, sizeof(line))){
            if(line[0] == '1'){
                door_open_close();
                uart_write_str("OK 1\n");
                ui_idle_draw_static_once();
            }else if(line[0] == '0'){
                door_close_only();
                uart_write_str("OK 0\n");
                ui_idle_draw_static_once();
            }else{
                uart_write_str("ERR\n");
            }
        }

        // ---- Keypad ----
        char k = keypad_getkey();
        if(k){
            if(!passMode){
                if(k=='#'){
                    passMode = 1;
                    passIdx  = 0;
                    lcd_clear();
                    lcd_goto(1,1); lcd_puts("ENTER PASS:");
                    lcd_goto(2,12); lcd_puts("#OK");
                }
            }else{
                if(k>='0' && k<='9'){
                    if(passIdx < PASS_LEN){
                        passBuf[passIdx++] = k;
                        lcd_goto(2,1);
                        for(uint8_t i=0;i<passIdx;i++) lcd_data('*');
                        lcd_puts("     ");
                    }
                }else if(k=='*'){
                    passMode = 0; passIdx = 0;
                    ui_idle_draw_static_once();
                }else if(k=='#'){
                    if(passIdx==PASS_LEN && pass_ok(passBuf)){
                        passMode = 0; passIdx = 0;
                        door_open_close();
                        ui_idle_draw_static_once();
                    }else{
                        passMode = 0; passIdx = 0;
                        lcd_msg("ACCESS DENIED","WRONG PASS");
                        __delay_ms(1200);
                        ui_idle_draw_static_once();
                    }
                }
            }
        }

        // ---- RFID (only idle) ----
        if(!passMode){
            if(rc522_request(PICC_REQIDL, tagType) == 0){
                if(rc522_anticoll(uid) == 0){
                    if(uid_allowed(uid)){
                        door_open_close();
                    }else{
                        lcd_msg("RFID DENIED","UNKNOWN CARD");
                        __delay_ms(1200);
                    }
                    ui_idle_draw_static_once();
                }
            }
        }

        __delay_ms(120);
    }
}
