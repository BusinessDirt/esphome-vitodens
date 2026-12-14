"""Load the P300 controller shared by the package and water heater."""
import esphome.config_validation as cv

DEPENDENCIES = ["usb_uart"]
CONFIG_SCHEMA = cv.Schema({})


async def to_code(config):
    pass
