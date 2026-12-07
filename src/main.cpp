/*These kind of comments are just titles*/
//These kinds of comments, when on their own new line, are meant to be replaced with code
//These kinds of comments, when to the right of a line of code, are just meant to be in-line comments

/*Libraries*/
#include "SPI.h"
#include "Adafruit_GFX.h"
#include "Adafruit_ILI9341.h"
#include "mcp2515_can.h"

/*Colour definitions*/
#define ILI9341_BLACK       0x0000  ///<   0,   0,   0
#define ILI9341_NAVY        0x000F  ///<   0,   0, 123
#define ILI9341_DARKGREEN   0x03E0  ///<   0, 125,   0
#define ILI9341_DARKCYAN    0x03EF  ///<   0, 125, 123
#define ILI9341_MAROON      0x7800  ///< 123,   0,   0
#define ILI9341_PURPLE      0x780F  ///< 123,   0, 123
#define ILI9341_OLIVE       0x7BE0  ///< 123, 125,   0
#define ILI9341_LIGHTGREY   0xC618  ///< 198, 195, 198
#define ILI9341_DARKGREY    0x7BEF  ///< 123, 125, 123
#define ILI9341_BLUE        0x001F  ///<   0,   0, 255
#define ILI9341_GREEN       0x07E0  ///<   0, 255,   0
#define ILI9341_CYAN        0x07FF  ///<   0, 255, 255
#define ILI9341_RED         0xF800  ///< 255,   0,   0
#define ILI9341_MAGENTA     0xF81F  ///< 255,   0, 255
#define ILI9341_YELLOW      0xFFE0  ///< 255, 255,   0
#define ILI9341_WHITE       0xFFFF  ///< 255, 255, 255
#define ILI9341_ORANGE      0xFD20  ///< 255, 165,   0
#define ILI9341_GREENYELLOW 0xAFE5  ///< 173, 255,  41
#define ILI9341_PINK        0xFC18  ///< 255, 130, 198

/*Pinouts to match the TFT display*/
#define TFT_CLK 13
#define TFT_MISO 12
#define TFT_MOSI 11
#define TFT_DC 9
#define TFT_CS 10
#define TFT_RST 8
#define THROTTLE_IN 14 //A0 analog pin
//#define CAN_CS ##

/*Initializing TFT object*/
Adafruit_ILI9341 tft = Adafruit_ILI9341(TFT_CS, TFT_DC, TFT_MOSI, TFT_CLK, TFT_RST, TFT_MISO);

/*Constans*/
#define RAW_THROTTLE_MIN 0.83
#define RAW_THROTTLE_MAX 4.37

/*Variables*/
float throttle_in = 0.0;
// float wheel_speed = 
// float latitude = 
// float longitude = 
// etc...

/*CAN STUFF*/
#define CAN_SPEED CAN_500KBPS
#define CAN_CONTROLLER_SPEED MCP_8MHz
//#define CAN_GPS_ID    HAVE TO DEFINE OURSELVES, ALL OF THE CAN STUFF WILL DEPEND ON HOW WE EDIT KEVIN'S TELEM FIRMWARE
mcp2515_can can(CAN_CS);

/*This struct contains all the components of a CAN message. dataLength must be <= 8, and the first [dataLength] 
positions of data[] must contain valid data*/
typedef uint8_t CanBuffer[8];
	struct CanMessage {
			uint32_t id;
			uint8_t dataLength;
			CanBuffer data;
	};


void setup() {
  /*Serial*/
  Serial.begin(9600);
  Serial.println("ILI9341 Test!"); 

  /*Pin modes*/
  pinMode(THROTTLE_IN, INPUT);
  //pinMode(TACH_IN); etc...
  //pinMode(CAN_CS, INPUT);

  /*Truly no idea what "rotation" does though it does sound funny, this is just a necessary initialization for the display*/
  tft.begin();
  tft.setRotation(1);
  tft.fillScreen(ILI9341_BLACK);

  // Title
  tft.setCursor(10, 10);
  tft.setTextSize(2);
  tft.setTextColor(ILI9341_CYAN);
  tft.print("SUPERMILEAGE");

  tft.drawFastHLine(10, 35, 300, ILI9341_CYAN);

  // Wheel speed title
  tft.setTextColor(ILI9341_WHITE);
  tft.setTextSize(2);
  tft.setCursor(10, 45);
  tft.print("WHEEL SPEED");

  /*Wheel speed units*/
  tft.setTextSize(2);
  tft.setCursor(190, 100);
  tft.print("km/h");

  // Throttle
  tft.setCursor(10, 135);
  tft.print("THROTTLE: ");

  tft.drawRect(10, 160, 300, 22, ILI9341_WHITE);
  tft.fillRect(12, 162, 118, 18, ILI9341_GREEN);

  // GPS status BLANK FOR NOW
  tft.setTextColor(ILI9341_GREEN);
  tft.setCursor(10, 195);
  tft.print("GPS:");

  SPI.begin();
  can.begin(CAN_SPEED, CAN_CONTROLLER_SPEED);
}


void loop() {
  /*Read, process, and display throttle, wheel angle, and gps*/
  sensor_handle();
  gps_handle();

  //Long delay just used for debugging for now
  delay(1);
  
  /*This is a current jank solution to solve the problem of the throttle writing over itself in place (i.e. the
  characters were getting printed on top of each other, so our solution was to print a black copy of each
  character before printing the new character. In theory we'd have to do this for wheel speed and GPS as well)*/
  tft.setCursor(150, 135);
  tft.setTextSize(2);
  tft.setTextColor(ILI9341_BLACK);
  tft.print(throttle_in);
}

void sensor_handle() {
  throttle_in = analogRead(THROTTLE_IN);
  //wheel_speed_in = ;
  
  //process throttle in
  //process wheel speed in

  /*Throttle*/
  tft.setTextSize(2);
  tft.setCursor(150, 135);
  tft.print(throttle_in);

  /*Wheel speed*/
  tft.setTextSize(7);
  tft.setCursor(10, 70);
  //tft.print(SOME_WHEEL_SPEED_VAR);
}

void gps_handle(){
  if (can.checkReceive() == CAN_MSGAVAIL) {
    CanMessage message;
    message.id = 0;
    message.dataLength = 8;
    can.readMsgBuf(&message.dataLength, message.data); 
    // Polling based read of CAN message
    message.id = can.getCanId();
    if (message.id == CAN_GPS_ID) {
      //process and display GPS CAN message
    }
  }
}

/*  Potentially useful diagnostics stuff for later
  uint8_t x = tft.readcommand8(ILI9341_RDMODE);
  Serial.print("Display Power Mode: 0x"); Serial.println(x, HEX);
  x = tft.readcommand8(ILI9341_RDMADCTL);
  Serial.print("MADCTL Mode: 0x"); Serial.println(x, HEX);
  x = tft.readcommand8(ILI9341_RDPIXFMT);
  Serial.print("Pixel Format: 0x"); Serial.println(x, HEX);
  x = tft.readcommand8(ILI9341_RDIMGFMT);
  Serial.print("Image Format: 0x"); Serial.println(x, HEX);
  x = tft.readcommand8(ILI9341_RDSELFDIAG);
  Serial.print("Self Diagnostic: 0x"); Serial.println(x, HEX); */
