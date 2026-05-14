#include "MainScreen.h"
#include "Config.h"
#include "DataTypes.h"
#include "DisplayConfig.h"
#include "drawing_utils.h"
#include "SplashScreen.h"
#include "ESPNowHandler.h"
#include "Roboto16.h"
#include "Roboto21.h"
#include "RobotoBold32.h"
#include "Roboto48.h"
#include <EEPROM.h>
#if ENABLE_SIMULATOR
#include "Simulator.h"
#endif

TFT_eSPI display = TFT_eSPI();
TFT_eSprite spr = TFT_eSprite(&display);

#if DISPLAY_WIDTH <= 320
#define DASH_GEAR_FONT RobotoBold32
#define DASH_RPM_FONT Roboto21
#define DASH_VSS_FONT RobotoBold32
#define DASH_VALUE_FONT Roboto21
#define DASH_RPM_VALUE_X DISPLAY_SCALE_X(382)
#else
#define DASH_GEAR_FONT Roboto48
#define DASH_RPM_FONT RobotoBold32
#define DASH_VSS_FONT Roboto48
#define DASH_VALUE_FONT AA_FONT_LARGE
#define DASH_RPM_VALUE_X DISPLAY_SCALE_X(390)
#endif

void drawConfigurablePanels(bool setup) {
  // Draw each enabled panel
  for (int i = 0; i < currentDisplayConfig.activePanelCount; i++) {
    DisplayPanel &panel = currentDisplayConfig.panels[i];
    if (panel.enabled && panel.position < 8) {
      drawModularDataPanel(panel, setup);
    }
  }
}

void drawModularDataPanel(const DisplayPanel &panel, bool setup) {
  // New panel positions to avoid RPM bar collision
  // RPM bar occupies roughly Y=40 to Y=150, so panels moved to avoid collision
  // Each panel is 80px tall, fitting 2 main panels per column + 1 bottom panel each
  int panelPositions[8][2] = {
    {DISPLAY_SCALE_X(240), DISPLAY_SCALE_Y(160)}, // Position 0: Left-Top (AFR)
    {DISPLAY_SCALE_X(80), DISPLAY_SCALE_Y(220)},  // Position 1: Left-Middle (TPS)
    {DISPLAY_SCALE_X(160), DISPLAY_SCALE_Y(220)}, // Position 2: Left-Bottom (IAT)
    {DISPLAY_SCALE_X(320), DISPLAY_SCALE_Y(160)}, // Position 3: Right-Top (MAP)
    {DISPLAY_SCALE_X(400), DISPLAY_SCALE_Y(160)}, // Position 4: Right-Middle (ADV)
    {DISPLAY_SCALE_X(400), DISPLAY_SCALE_Y(220)}, // Position 5: Right-Bottom (FP)
    {DISPLAY_SCALE_X(240), DISPLAY_SCALE_Y(220)}, // Position 6: Center-Left (Coolant)
    {DISPLAY_SCALE_X(320), DISPLAY_SCALE_Y(220)}  // Position 7: Center-Right (Voltage)
  };
  
  if (panel.position >= 8) return;
  
  int x = panelPositions[panel.position][0];
  int y = panelPositions[panel.position][1];
  
  // Get current value
  float currentValue = getDataValue(panel.dataSource);
  
  // Get color based on data source and value
  uint16_t color = getDataSourceColor(panel.dataSource, currentValue);
  
  // Use existing drawDataBox function with enhanced parameters
  static float lastValues[8] = {-999, -999, -999, -999, -999, -999, -999, -999};
  
  if (setup || lastValues[panel.position] != currentValue) {
    drawDataBox(x, y, panel.label, currentValue, color, lastValues[panel.position], panel.decimals, setup);
    lastValues[panel.position] = currentValue;
  }
}

void drawConfigurableIndicators() {
  // Draw indicators based on configuration
  // Position indicators in the middle area between left/right columns
  // IAT and FP panels are at Y=280-360, center panels at Y=285-365
  // Place indicators between the main columns at Y=330
  int indicatorX = DISPLAY_SCALE_X(5);
  int indicatorY = DISPLAY_SCALE_Y(290);
  int indicatorWidth = DISPLAY_SCALE_X(60);
  
  // Pack enabled indicators without gaps
  int currentPosition = 0;
  for (int i = 0; i < currentDisplayConfig.activeIndicatorCount; i++) {
    IndicatorConfig &indicator = currentDisplayConfig.indicators[i];
    if (indicator.enabled && indicator.position < 8) {
      bool state = getIndicatorValue(indicator.indicator);
      // Use currentPosition instead of indicator.position to pack without gaps
      drawSmallButton(indicatorX + (indicatorWidth * currentPosition), indicatorY, indicator.label, state);
      currentPosition++; // Increment position for next enabled indicator
    }
  }
}

// New function to replace itemDraw with configurable panels
void drawConfigurableData(bool setup) {
  // Draw RPM and VSS with reduced frequency update (only when changed or setup)
  static uint32_t lastRpmUpdate = 0;
  static unsigned int lastVss = 999; // Different initial value to force first update
  if (lastRpm != rpm || lastVss != vss || setup || (millis() - lastRpmUpdate > 100)) {
    drawRPMBarBlocks(rpm); // Use default maxRPM from config
    
    // Draw Gear Position in top left corner
    static int lastGear = -1;
    // Use global currentGear from RusEFI CAN data if available, otherwise calculate
    int displayGear = currentGear; // Global currentGear from RusEFI
    if (currentGear == 0) {
      // Fallback to simple gear calculation if no CAN data (max gear 5)
      displayGear = (vss > 0 && rpm > 800) ? ((rpm / 1000) + (vss / 40)) % 5 + 1 : 0;
    }
    if (setup || lastGear != displayGear) {
      int gearW = DISPLAY_SCALE_X(70);
      int gearH = DISPLAY_SCALE_Y(70);
      spr.createSprite(gearW, gearH);
      spr.fillSprite(TFT_BLACK);
      spr.setTextDatum(MC_DATUM);
      spr.loadFont(DASH_GEAR_FONT);
      spr.setTextColor(TFT_CYAN, TFT_BLACK, true);
      if (displayGear == 0) {
        spr.drawString("N", gearW / 2, gearH / 2);
      } else {
        spr.drawNumber(displayGear, gearW / 2, gearH / 2);
      }
      spr.pushSprite(DISPLAY_SCALE_X(8), DISPLAY_SCALE_Y(8));
      spr.deleteSprite();
      
      // Draw GEAR label below gear position
      int gearLabelH = DISPLAY_SCALE_Y(20);
      spr.createSprite(gearW, gearLabelH);
      spr.fillSprite(TFT_BLACK);
      spr.setTextDatum(MC_DATUM);
      spr.loadFont(AA_FONT_SMALL);
      spr.setTextColor(TFT_WHITE, TFT_BLACK, true);
      spr.drawString("GEAR", gearW / 2, gearLabelH / 2);
      spr.pushSprite(DISPLAY_SCALE_X(8), DISPLAY_SCALE_Y(66));
      spr.deleteSprite();
      
      lastGear = displayGear;
    }
    
    // Draw RPM value with proper positioning
    int rpmW = DISPLAY_SCALE_X(80);
    int rpmH = DISPLAY_SCALE_Y(40);
    spr.createSprite(rpmW, rpmH);
    spr.fillSprite(TFT_BLACK);
    spr.setTextDatum(MC_DATUM);
    spr.loadFont(DASH_RPM_FONT);
    spr.setTextColor(TFT_WHITE, TFT_BLACK, true);
    spr.drawNumber(rpm, rpmW / 2, rpmH / 2);
    spr.pushSprite(DASH_RPM_VALUE_X, DISPLAY_SCALE_Y(65));
    spr.deleteSprite();
    
    // Draw VSS value with proper positioning
    int vssW = DISPLAY_SCALE_X(100);
    int vssH = DISPLAY_SCALE_Y(50);
    spr.createSprite(vssW, vssH);
    spr.fillSprite(TFT_BLACK);
    spr.setTextDatum(MC_DATUM);
    spr.loadFont(DASH_VSS_FONT);
    spr.setTextColor(TFT_WHITE, TFT_BLACK, true);
    spr.drawNumber(vss, vssW / 2, vssH / 2);
    spr.pushSprite(DISPLAY_SCALE_X(190), DISPLAY_SCALE_Y(115));
    spr.deleteSprite();
    
    // Draw "kph" unit label aligned with VSS
    int unitW = DISPLAY_SCALE_X(50);
    int unitH = DISPLAY_SCALE_Y(25);
    spr.createSprite(unitW, unitH);
    spr.fillSprite(TFT_BLACK);
    spr.setTextDatum(MC_DATUM);
    spr.loadFont(AA_FONT_SMALL);
    spr.setTextColor(TFT_WHITE, TFT_BLACK, true);
    spr.drawString("kph", unitW / 2, unitH / 2);
    spr.pushSprite(DISPLAY_SCALE_X(280), DISPLAY_SCALE_Y(120));
    spr.deleteSprite();
    
    lastRpm = rpm;
    lastVss = vss;
    lastRpmUpdate = millis();
  }
  
  // Draw configurable panels with reduced frequency
  static uint32_t lastPanelUpdate = 0;
  if (setup || (millis() - lastPanelUpdate > 50)) { // Update panels every 50ms max
    drawConfigurablePanels(setup);
    lastPanelUpdate = millis();
  }
  
  // Draw configurable indicators with reduced frequency
  static uint32_t lastIndicatorUpdate = 0;
  if (setup || (millis() - lastIndicatorUpdate > 100)) { // Update indicators every 100ms max
    drawConfigurableIndicators();
    lastIndicatorUpdate = millis();
  }
}

void drawDataBox(int x, int y, const char *label, const float value, uint16_t labelColor, const float valueToCompare, const int decimal, bool setup) {
  const int BOX_WIDTH = DISPLAY_SCALE_X(70);
  const int BOX_HEIGHT = DISPLAY_SCALE_Y(70);
  const int LABEL_HEIGHT = BOX_HEIGHT / 2;

  if (setup) {
    // Clear the entire data box area first only during setup
    // display.fillRect(x, y, BOX_WIDTH, BOX_HEIGHT, TFT_BLACK);

    spr.loadFont(AA_FONT_SMALL);
    spr.createSprite(BOX_WIDTH, LABEL_HEIGHT);
    // spr.fillSprite(TFT_BLACK);  // Clear sprite background
    spr.setTextColor(labelColor, TFT_BLACK, true);
    spr.setTextDatum(TC_DATUM);
    spr.drawString(label, BOX_WIDTH / 2, DISPLAY_SCALE_Y(5));
    if (label == "AFR") {
      spr.pushSprite(x - DISPLAY_SCALE_X(10), y);
    } else {
      spr.pushSprite(x, y);
    }
    spr.deleteSprite();
  }
  
  if (setup || valueToCompare != value) {
    spr.loadFont(DASH_VALUE_FONT);
    spr.createSprite(BOX_WIDTH, LABEL_HEIGHT);
    spr.fillSprite(TFT_ORANGE);  // Clear sprite background
    spr.setTextDatum(TC_DATUM);
    spr.setTextColor(labelColor, TFT_ORANGE, true);
    if (decimal > 0) {
      spr.drawFloat(value, decimal, BOX_WIDTH / 2, DISPLAY_SCALE_Y(5));
    } else {
      spr.drawNumber(value, BOX_WIDTH / 2, DISPLAY_SCALE_Y(5));
    }
    spr.pushSprite(x, y + LABEL_HEIGHT - DISPLAY_SCALE_Y(15));
    spr.deleteSprite();
  }
}
