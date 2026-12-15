import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import water_heater
from esphome.const import CONF_ID

ns = cg.esphome_ns.namespace("vito_dhw")
Tank = ns.class_("Tank", cg.Component, water_heater.WaterHeater)
CONFIG_SCHEMA = water_heater.water_heater_schema(Tank).extend(cv.COMPONENT_SCHEMA)

async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await water_heater.register_water_heater(var, config)
