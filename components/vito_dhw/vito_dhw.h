#pragma once
#include "esphome/components/vitodens/vitodens.h"
#include "esphome/components/water_heater/water_heater.h"
#include "esphome/core/component.h"
#include "esphome/core/hal.h"
namespace esphome::vito_dhw {
class Tank : public Component, public water_heater::WaterHeater {
 public:
  water_heater::WaterHeaterCallInternal make_call() override {
    return water_heater::WaterHeaterCallInternal(this);
  }
  void control(const water_heater::WaterHeaterCall& call) override {
    vitodens::controller().request(12, call.get_target_temperature(), millis());
  }
  void report(float actual, float target, bool enabled) {
    this->set_current_temperature(actual);
    this->set_target_temperature_(target);
    this->set_mode_(enabled ? water_heater::WATER_HEATER_MODE_GAS
                            : water_heater::WATER_HEATER_MODE_OFF);
    this->publish_state();
  }

 protected:
  water_heater::WaterHeaterTraits traits() override {
    water_heater::WaterHeaterTraits t;
    t.set_supports_current_temperature(true);
    t.add_feature_flags(water_heater::WATER_HEATER_SUPPORTS_TARGET_TEMPERATURE);
    t.set_min_temperature(50);
    t.set_max_temperature(60);
    t.set_target_temperature_step(1);
    return t;
  }
};
}  // namespace esphome::vito_dhw
