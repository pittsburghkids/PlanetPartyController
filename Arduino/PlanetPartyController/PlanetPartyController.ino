#include "Globals.h"
#include "device/usbd_pvt.h"

// MIDI IN endpoint (board to host). CDC takes 0x81/0x82/0x01, then MIDI IN is allocated.
// Changes only if a USB interface is added before MIDI.
#define MIDI_IN_EP 0x83

uint8_t resetReason = 0;

void setup()
{
  // Read before the watchdog starts; enabling it makes a later read unreliable.
  resetReason = rp2040.getResetReason();

  // Board select. Read first so USB can be named after the board.
  {
    pinMode(BOARD_ID_0, INPUT_PULLUP);
    pinMode(BOARD_ID_1, INPUT_PULLUP);
    pinMode(BOARD_ID_2, INPUT_PULLUP);

    int boardId0 = (digitalRead(BOARD_ID_0) == LOW) ? 1 : 0;
    int boardId1 = (digitalRead(BOARD_ID_1) == LOW) ? 1 : 0;
    int boardId2 = (digitalRead(BOARD_ID_2) == LOW) ? 1 : 0;

    boardId = (boardId2 << 2) | (boardId1 << 1) | boardId0;
  }
  // USB name and serial, unique per board.
  // Names must start with "Pico" (the app filters on it).
  // Serials carry USB_SERIAL_VERSION so macOS doesn't reuse cached entries.
  switch (boardId)
  {
  case 0:
    TinyUSBDevice.setProductDescriptor("Pico Center");
    TinyUSBDevice.setSerialDescriptor("PP-CENTER-" USB_SERIAL_VERSION);
    break;
  case 1:
    TinyUSBDevice.setProductDescriptor("Pico Pegs");
    TinyUSBDevice.setSerialDescriptor("PP-PEGS-" USB_SERIAL_VERSION);
    break;
  case 4:
    TinyUSBDevice.setProductDescriptor("Pico Lever A");
    TinyUSBDevice.setSerialDescriptor("PP-LEVER-A-" USB_SERIAL_VERSION);
    break;
  case 5:
    TinyUSBDevice.setProductDescriptor("Pico Lever B");
    TinyUSBDevice.setSerialDescriptor("PP-LEVER-B-" USB_SERIAL_VERSION);
    break;
  case 6:
    TinyUSBDevice.setProductDescriptor("Pico Lever C");
    TinyUSBDevice.setSerialDescriptor("PP-LEVER-C-" USB_SERIAL_VERSION);
    break;
  }

  // Initialize USB.
  {
    if (!TinyUSBDevice.isInitialized())
    {
      TinyUSBDevice.begin(0);
    }
  }

  // Initialize MIDI.
  {
    MIDI.begin(MIDI_CHANNEL_OMNI);

    if (TinyUSBDevice.mounted())
    {
      TinyUSBDevice.detach();
      delay(10);
      TinyUSBDevice.attach();
    }
  }

  // Buttons
  {
    buttons[0].attach(SWITCH_ONE_PIN, INPUT_PULLUP);
    buttons[0].setPressedState(LOW);

    buttons[1].attach(SWITCH_TWO_PIN, INPUT_PULLUP);
    buttons[1].setPressedState(LOW);

    buttons[2].attach(SWITCH_THREE_PIN, INPUT_PULLUP);
    buttons[2].setPressedState(LOW);

    buttons[3].attach(SWITCH_FOUR_PIN, INPUT_PULLUP);
    buttons[3].setPressedState(LOW);

    buttons[4].attach(SWITCH_FIVE_PIN, INPUT_PULLUP);
    buttons[4].setPressedState(LOW);

    buttons[5].attach(SWITCH_SIX_PIN, INPUT_PULLUP);
    buttons[5].setPressedState(LOW);
  }

  // Encoders
  {
    encoderOne.begin();
    encoderTwo.begin();
  }

  // LEDs
  {
    FastLED.addLeds<WS2812B, LED_DATA_PIN, GRB>(leds, LED_COUNT)
        .setCorrection(TypicalLEDStrip);
    FastLED.setBrightness(208);
  }

  // Board setup.
  switch (boardId)
  {
  case 0:
    setupCenter();
    break;
  case 1:
    setupPegs();
    break;
  default:
    setupLever();
    break;
  }

  // Watchdog. Reboots the board if USB stops taking our MIDI data (see loop).
  rp2040.wdt_begin(5000);
}

void loop()
{
  // Feed the watchdog only while USB is taking our MIDI data.
  // A stuck board reboots, which the host sees as a replug.
  if (TinyUSBDevice.mounted() && !usbd_edpt_busy(0, MIDI_IN_EP) && !usbd_edpt_stalled(0, MIDI_IN_EP))
  {
    rp2040.wdt_reset();
  }

  // Wait for USB.
  if (!TinyUSBDevice.mounted())
  {
    return;
  }

  // Heartbeat. Channel pressure once a second; value is the last reset reason (4 = watchdog).
  // Also keeps data flowing so an idle stuck board is caught.
  static unsigned long lastHeartbeat = 0;
  if (millis() - lastHeartbeat >= 1000)
  {
    lastHeartbeat = millis();
    MIDI.sendAfterTouch(resetReason, boardId + 1);
  }

  // Update buttons.
  for (int i = 0; i < BUTTON_COUNT; i++)
  {
    buttons[i].update();
  }

  // Board funtions.
  switch (boardId)
  {
  case 0:
    loopCenter();
    break;
  case 1:
    loopPegs();
    break;
  default:
    loopLever();
    break;
  }

  // LEDs

  FastLED.show();
}
