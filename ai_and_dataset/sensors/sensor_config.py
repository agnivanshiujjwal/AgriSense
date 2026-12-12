"""
AgriSense Sensor Configuration
"""

# ============================================================
# SERIAL CONFIGURATION
# ============================================================

# CHANGE THIS TO YOUR ARDUINO NANO WWW PORT
SERIAL_PORT = "COM7"

# Arduino baud rate
BAUD_RATE = 9600


# ============================================================
# SENSOR CONFIGURATION
# ============================================================

DHT11_ENABLED = True

SENSOR_NAME = "DHT11"


# ============================================================
# READING CONFIGURATION
# ============================================================

# How old a reading can be before we consider it stale
MAX_READING_AGE_SECONDS = 10


# ============================================================
# DEBUG
# ============================================================

DEBUG = True