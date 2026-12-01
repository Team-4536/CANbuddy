#include <zephyr/logging/log.h>
#include <zephyr/kernel.h>
#include <zephyr/zbus/zbus.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/led_strip.h>
#include <zephyr/irq.h>

#include "zbus_can.h"

#include <pixlib/generator.h>

#define LOG_LEVEL LOG_LEVEL_DBG
LOG_MODULE_REGISTER(strip);

using namespace px;

#ifdef TEST_STRIP
#define UPDATE_PERIOD 20
#else
#define UPDATE_PERIOD 20
#endif

#define STRIP_NODE DT_ALIAS(strip)

#if DT_NODE_HAS_PROP(STRIP_NODE, chain_length)
#define STRIP_LEN DT_PROP(STRIP_NODE, chain_length)
#else
#error strip chain-len not specified
#endif

ZBUS_MSG_SUBSCRIBER_DEFINE(strip_listener);
ZBUS_CHAN_ADD_OBS(zbus_can, strip_listener, 0);

static struct led_rgb backing[STRIP_LEN];
const struct device *strip = DEVICE_DT_GET(STRIP_NODE);

static void update(Generator *g) {
  size_t size = g->getSize();

  for (index_t i = 0; i < size; i++) {
    Pixel p = g->get(i);
    backing[i] = {p.rgb.red, p.rgb.green, p.rgb.blue};
  }
  int irql = irq_lock();
  int ret = led_strip_update_rgb(strip, backing, size);
  irq_unlock(irql);

  if (ret) {
    LOG_ERR("couldn't update strip: %d", ret);
  }
}

K_TIMER_DEFINE(strip_timer, NULL, NULL);

#ifdef TEST_STRIP
#define LEFT_SIZE 9
#define RIGHT_SIZE 10
#define TOP_SIZE 9
#else
#define LEFT_SIZE 15
#define RIGHT_SIZE 15
#define TOP_SIZE 28
#endif

#define LR_STROBE_PERIOD 15

void strip_loop() {
  if (!device_is_ready(strip)) {
    LOG_INF("strip device is not ready");
  }

  auto standby = (new Rainbow(STRIP_LEN, HSV(0, 255, 10)))->withShift(0, 1);
  // the entire length of the strip
  auto all = new Stitch(STRIP_LEN);

  // left side
  auto left = new Stack(LEFT_SIZE);
  auto l_bg= new Chase(LEFT_SIZE, Pixel::Green());
  // masked left
  auto l_mbg = new mask::Linear(LEFT_SIZE, l_bg, LEFT_SIZE, 0);

  auto l_strobe_color = new Solid(LEFT_SIZE, Pixel::White());
  auto l_strobe = l_strobe_color->withStrobe(LR_STROBE_PERIOD);

  auto top = new Stack(TOP_SIZE);

  auto right = new Stack(RIGHT_SIZE);
  auto r_bg = new Chase(RIGHT_SIZE, Pixel::Green());
  auto r_mbg = new mask::Linear(RIGHT_SIZE, r_bg, RIGHT_SIZE, 0);

  auto r_strobe_color = new Solid(RIGHT_SIZE, Pixel::White());
  auto r_strobe = r_strobe_color->withStrobe(LR_STROBE_PERIOD);

  left->push(l_mbg);
  left->push(l_strobe);
  right->push(r_mbg);
  right->push(r_strobe);

  l_strobe->disable();
  r_strobe->disable();

  auto strobe = new Solid(TOP_SIZE, Pixel(0xff,0x8c,0));
  #ifdef TEST_STRIP
  top->push(strobe->withStrobe(20)->withCycle(3, 2));
  #else
  top->push(strobe->withStrobe(25)->withCycle(3, 2));
  #endif

  all->push(left);
  all->push(top);
  all->push(right->withReverse());

  uint8_t last_coral = 255;
  uint8_t last_elevator = 0;
  uint8_t last_elevator_set = 0;
  uint8_t last_chute = 0;

  bool enabled = false;
  bool ignore_rio = false;

  k_timer_start(&strip_timer, K_NO_WAIT, K_MSEC(UPDATE_PERIOD));
  while (true) {
    uint32_t n = k_timer_status_sync(&strip_timer);
    if (n > 1) {
      LOG_INF("%d timer expires", n);
    }

    int zbus_stat = 0;

    const struct zbus_channel *chan;
    struct zbus_can_msg msg;

    do {
      zbus_stat = zbus_sub_wait_msg(&strip_listener,
        &chan,
        &msg,
        K_NO_WAIT);
      if (zbus_stat == 0) {
        switch (msg.source) {
        case CAN_SOURCE_RIO:
          if (ignore_rio && msg.rio.matchNumber != 511) {
            LOG_INF("ignore rio msg");
            break;
          } else if (msg.rio.matchNumber == 511) {
            ignore_rio = true;
          }
          //LOG_INF("rio msg, enabled %d, red %d, test %d", msg.rio.enabled, msg.rio.redAlliance, msg.rio.testMode);
          if (msg.rio.redAlliance) {
            l_bg->setColor(Pixel::Red());
            r_bg->setColor(Pixel::Red());
          } else {
            l_bg->setColor(Pixel::Blue());
            r_bg->setColor(Pixel::Blue());
          }
          if (enabled != msg.rio.enabled) {
            LOG_INF("toggling enabled");
          }
          enabled = msg.rio.enabled;

          break;
        case CAN_SOURCE_TEAM:
          //LOG_INF("team msg %d, %d", msg.manipulator.elevatorPos, msg.manipulator.coralState);
          if (last_coral != msg.manipulator.coralState) {
            last_coral = msg.manipulator.coralState;
            LOG_INF("coral changed %d", last_coral);
          }
          if (last_elevator != msg.manipulator.elevatorPos || last_chute != msg.manipulator.chuteState) {
            // indicate the normalized position with rising sequence
            last_chute = msg.manipulator.chuteState;
            last_elevator = msg.manipulator.elevatorPos;
            LOG_INF("elevator changed %d, %d", last_elevator, last_chute);
            index_t newEnd = last_elevator * LEFT_SIZE / 100;
            LOG_INF("new end %d", newEnd);
            l_mbg->setEnd(newEnd);
            r_mbg->setEnd(newEnd);
            if (last_elevator <= 2) {
              LOG_INF("enable chute strobe");
              strobe->enable();
            } else {
              LOG_INF("disable chute strobe");
              strobe->disable();
            }
          }
          if (last_elevator_set != msg.manipulator.selectedSetPoint) {
            last_elevator_set = msg.manipulator.selectedSetPoint;
            switch (last_elevator_set) {
            case 1: // l2
              // blick twice, white
              l_strobe = l_strobe->withCycle(2, 2);
              l_strobe_color->setColor(Pixel::White());
              l_strobe->enable();
              r_strobe = r_strobe->withCycle(2, 2);
              r_strobe_color->setColor(Pixel::White());
              r_strobe->enable();
              break;
            case 2: // l3
              // blick three, white
              l_strobe = l_strobe->withCycle(3, 2);
              l_strobe_color->setColor(Pixel::White());
              l_strobe->enable();
              r_strobe = r_strobe->withCycle(3, 2);
              r_strobe_color->setColor(Pixel::White());
              r_strobe->enable();
              break;
            case 3: // l4
              // blick four, white
              l_strobe = l_strobe->withCycle(4, 2);
              l_strobe_color->setColor(Pixel::White());
              l_strobe->enable();
              r_strobe = r_strobe->withCycle(4, 2);
              r_strobe_color->setColor(Pixel::White());
              r_strobe->enable();
              break;
            case 4: // algae l2
              // blink twice, not white
              l_strobe = l_strobe->withCycle(2, 2);
              l_strobe_color->setColor(Pixel(0xff,0,0xff));
              l_strobe->enable();
              r_strobe = r_strobe->withCycle(2, 2);
              r_strobe_color->setColor(Pixel(0xff,0,0xff));
              r_strobe->enable();
              break;
            case 5: // algae l3
              // blink three, not white
              l_strobe = l_strobe->withCycle(3, 2);
              l_strobe_color->setColor(Pixel(0xff,0,0xff));
              l_strobe->enable();
              r_strobe = r_strobe->withCycle(3, 2);
              r_strobe_color->setColor(Pixel(0xff,0,0xff));
              r_strobe->enable();
              break;
              default:
              l_strobe->disable();
              r_strobe->disable();
            }
          }
          break;
        default:
          LOG_INF("unknown msg");
          break;
        }
      }
    } while (zbus_stat == 0);

    if (enabled) {
      update(all);
      all->next();
    } else {
      update(standby);
      standby->next();
    }
  }
}

K_THREAD_DEFINE(
    t_strip,
    1024,
    &strip_loop,
    0, 0, 0,
    5,
    0,
    1000);


    /*
ZBUS_CHAN_DEFINE(
    zbus_strip,
    struct zbus_strip_msg,
    NULL,
    NULL,
    ZBUS_OBSERVERS(strip_listener),
    {});
*/
