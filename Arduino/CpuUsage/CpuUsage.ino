#include <FastLED.h>

FASTLED_USING_NAMESPACE

#if defined(FASTLED_VERSION) && (FASTLED_VERSION < 3001000)
#warning "Requires FastLED 3.1 or later; check github for latest code."
#endif

#define DATA_PIN_CPU    3
#define DATA_PIN_CASE    10
//#define CLK_PIN   4
#define LED_TYPE    WS2811
#define COLOR_ORDER GRB
#define NUM_LEDS    17
CRGB CpuLeds[NUM_LEDS];
CRGB CaseLeds[NUM_LEDS];

#define BRIGHTNESS          100
#define FRAMES_PER_SECOND  120

void setup() {
  // delay(3000); // 3 second delay for recovery
  Serial.begin(115200); // Start serial communication at 115200 baud
  while(!Serial);
  // tell FastLED about the LED strip configuration
  FastLED.addLeds<LED_TYPE,DATA_PIN_CPU,COLOR_ORDER>(CpuLeds, NUM_LEDS).setCorrection(TypicalLEDStrip);
  FastLED.addLeds<LED_TYPE,DATA_PIN_CASE,COLOR_ORDER>(CaseLeds, NUM_LEDS).setCorrection(TypicalLEDStrip);

  // set master brightness control
  FastLED.setBrightness(BRIGHTNESS);
}
// CPU: 0-7
// Case: 0-5
//Return unrounded, normalised cpu index 
float calculateLedI(int cent,int type) { //type 0:cpu; type 1:case; cent is 0-99
  float LedIndex = 0;
  if (type == 0) {
    cent -= 25;
    if (cent<0){cent+=100 ;}
    LedIndex = cent/12.5;
  } else {
    LedIndex = cent/16.667;
  }
  return LedIndex;
}

int hueRamp(int cent) {
  float gradStart = (100/3)*2;
  int gradEnd = 100;
  int hueStart = 96;
  int hueEnd = 0;
  // float hueDelta = (hueEnd - hueStart)/100;
  float hueDelta = -0.96;
  cent = max(gradStart,min(gradEnd,cent));
  cent -= gradStart;
  cent *= 3;
  return int(hueStart + hueDelta*cent);
}

void clear(){
  fill_solid(CpuLeds, NUM_LEDS, CRGB::Black);
  fill_solid(CaseLeds, NUM_LEDS, CRGB::Black);
}

int masterI = 0;
int j = 0;
int k = 0;
float cpuUsage = 0;
float prevUsage = 0;
float usageStep = 0;
float cpuTemp = 0;
float prevTemp = 0;
float tempStep = 0;
float usageFill = 0;
float tempFill = 0;
float tfPart;
float ufPart;
float cpuTempExtract;
void loop()
{
  // Call the current pattern function once, updating the 'CpuLeds' array
  while (1) {
    // Get serial values
    while(!Serial);
    prevUsage = cpuUsage;
    prevTemp = cpuTemp;
    if (Serial.available()) {
      String data = Serial.readStringUntil('\n');
      // Serial.print("Received: ");
      // Serial.println(data);
      int Comma = data.indexOf(',');
      if (Comma != -1) {
          // Extract CPU Usage
          cpuUsage = data.substring(0, Comma).toFloat();
          cpuUsage = min(cpuUsage,99.99);
          // Extract CPU temp
          cpuTempExtract = data.substring(Comma + 1).toFloat();
          if (cpuTempExtract > 10 && cpuTempExtract < 100) { 
            cpuTemp = cpuTempExtract;
          }
      }
      while (Serial.available()) { Serial.read(); } 
    }
    usageStep = (cpuUsage - prevUsage)/50;
    tempStep = (cpuTemp - prevTemp)/50;
    for (k = 0;k<50;k++) {
      usageFill =  prevUsage + (usageStep*k);
      tempFill =  prevTemp + (tempStep*k);
      clear();
      // CPU fill loop
      for (j=0;j<=tempFill;j+=12.5) {
        CpuLeds[int(calculateLedI(j,0))]= CHSV(hueRamp(j),255,255);
      }
      // Case fill loop
      for (j=0;j<=usageFill;j+=16.67) {
        CaseLeds[int(calculateLedI(j,1))]= CHSV(96,255,255);
      }

      // Cpu fractional part
      tfPart = calculateLedI(tempFill,0) - int(calculateLedI(tempFill,0));
      CpuLeds[int(calculateLedI(tempFill,0))] = CHSV(hueRamp(tempFill),255,(tfPart*255));
      // Case fractional part
      ufPart = calculateLedI(usageFill,1) - int(calculateLedI(usageFill,1));
      CaseLeds[int(calculateLedI(usageFill,1))] = CHSV(96,255,(ufPart*255));
      FastLED.show();
      FastLED.delay(8);
    }
  }
}
