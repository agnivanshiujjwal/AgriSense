"""
============================================================
                AGRISENSE SENSOR READER
============================================================

Reads sensor data from Arduino Nano through USB Serial.

Sensors:
    DHT11
    Soil Moisture
    MQ-2
    MQ-135

Arduino JSON:

{
    "temperature":29.3,
    "humidity":77.6,
    "soil":85,
    "soilRaw":153,
    "mq2":416,
    "mq135":100
}

============================================================
"""

import json
import threading
import time

import serial
from serial import SerialException

from sensors.sensor_config import (
    SERIAL_PORT,
    BAUD_RATE,
    MAX_READING_AGE_SECONDS,
    DEBUG
)

# ============================================================
# GLOBAL SENSOR DATA
# ============================================================

latest_sensor_data = {

    "status": "offline",

    "temperature": None,
    "temperature_unit": "°C",

    "humidity": None,
    "humidity_unit": "%",

    "soil": None,
    "soilRaw": None,

    "mq2": None,
    "mq135": None,

    "last_update": None,

    "message": "Arduino not connected"
}


# ============================================================
# THREAD LOCK
# ============================================================

data_lock = threading.Lock()


# ============================================================
# GET SENSOR DATA
# ============================================================

def get_sensor_data():

    """
    Return latest sensor data.
    """

    with data_lock:

        data = latest_sensor_data.copy()


    # --------------------------------------------------------
    # Check stale reading
    # --------------------------------------------------------

    if data["last_update"] is not None:

        age = (
            time.time()
            - data["last_update"]
        )


        if age > MAX_READING_AGE_SECONDS:

            data["status"] = "stale"

            data["message"] = (
                "Sensor reading is outdated"
            )


    return data


# ============================================================
# UPDATE SENSOR DATA
# ============================================================

def update_sensor_data(
    temperature,
    humidity,
    soil=None,
    soilRaw=None,
    mq2=None,
    mq135=None
):

    global latest_sensor_data


    with data_lock:

        latest_sensor_data = {

            "status":
                "online",


            # ------------------------------------------------
            # DHT11
            # ------------------------------------------------

            "temperature":
                round(
                    float(temperature),
                    2
                )
                if temperature is not None
                else None,

            "temperature_unit":
                "°C",


            "humidity":
                round(
                    float(humidity),
                    2
                )
                if humidity is not None
                else None,

            "humidity_unit":
                "%",


            # ------------------------------------------------
            # SOIL
            # ------------------------------------------------

            "soil":
                int(soil)
                if soil is not None
                else None,


            "soilRaw":
                int(soilRaw)
                if soilRaw is not None
                else None,


            # ------------------------------------------------
            # MQ SENSORS
            # ------------------------------------------------

            "mq2":
                int(mq2)
                if mq2 is not None
                else None,


            "mq135":
                int(mq135)
                if mq135 is not None
                else None,


            # ------------------------------------------------
            # TIMESTAMP
            # ------------------------------------------------

            "last_update":
                time.time(),


            "message":
                "Sensor reading received"
        }


# ============================================================
# PROCESS ONE SERIAL LINE
# ============================================================

def process_serial_line(line):

    """
    Process one Arduino Serial line.

    Normal robot messages are ignored.

    Only JSON sensor messages are processed.
    """

    line = line.strip()


    # --------------------------------------------------------
    # Empty line
    # --------------------------------------------------------

    if not line:

        return


    # --------------------------------------------------------
    # DEBUG OUTPUT
    # --------------------------------------------------------

    if DEBUG:

        print(
            f"[Sensor] {line}"
        )


    # --------------------------------------------------------
    # IGNORE NORMAL ROBOT TEXT
    # --------------------------------------------------------

    if not (
        line.startswith("{")
        and
        line.endswith("}")
    ):

        return


    # --------------------------------------------------------
    # PARSE JSON
    # --------------------------------------------------------

    try:

        data = json.loads(line)

    except json.JSONDecodeError:

        if DEBUG:

            print(
                "[AgriSense] Invalid JSON received."
            )

        return


    # --------------------------------------------------------
    # JSON MUST BE OBJECT
    # --------------------------------------------------------

    if not isinstance(data, dict):

        return


    # --------------------------------------------------------
    # ARDUINO ERROR
    # --------------------------------------------------------

    if data.get("status") == "error":

        global latest_sensor_data


        with data_lock:

            latest_sensor_data = {

                "status":
                    "error",

                "temperature":
                    None,

                "temperature_unit":
                    "°C",

                "humidity":
                    None,

                "humidity_unit":
                    "%",

                "soil":
                    None,

                "soilRaw":
                    None,

                "mq2":
                    None,

                "mq135":
                    None,

                "last_update":
                    time.time(),

                "message":
                    data.get(
                        "message",
                        "Sensor error"
                    )
            }

        return


    # ========================================================
    # GET VALUES
    # ========================================================

    temperature = data.get(
        "temperature"
    )


    humidity = data.get(
        "humidity"
    )


    soil = data.get(
        "soil"
    )


    soilRaw = data.get(
        "soilRaw"
    )


    mq2 = data.get(
        "mq2"
    )


    mq135 = data.get(
        "mq135"
    )


    # ========================================================
    # VALIDATE DHT11
    # ========================================================

    if (
        temperature is None
        or
        humidity is None
    ):

        if DEBUG:

            print(
                "[AgriSense] "
                "DHT11 data missing."
            )

        return


    # ========================================================
    # CONVERT VALUES SAFELY
    # ========================================================

    try:

        temperature = float(
            temperature
        )

        humidity = float(
            humidity
        )

    except (
        ValueError,
        TypeError
    ):

        if DEBUG:

            print(
                "[AgriSense] "
                "Invalid DHT11 values."
            )

        return


    # --------------------------------------------------------
    # Soil
    # --------------------------------------------------------

    try:

        if soil is not None:

            soil = int(soil)

    except (
        ValueError,
        TypeError
    ):

        soil = None


    # --------------------------------------------------------
    # Soil Raw
    # --------------------------------------------------------

    try:

        if soilRaw is not None:

            soilRaw = int(soilRaw)

    except (
        ValueError,
        TypeError
    ):

        soilRaw = None


    # --------------------------------------------------------
    # MQ-2
    # --------------------------------------------------------

    try:

        if mq2 is not None:

            mq2 = int(mq2)

    except (
        ValueError,
        TypeError
    ):

        mq2 = None


    # --------------------------------------------------------
    # MQ-135
    # --------------------------------------------------------

    try:

        if mq135 is not None:

            mq135 = int(mq135)

    except (
        ValueError,
        TypeError
    ):

        mq135 = None


    # ========================================================
    # UPDATE GLOBAL DATA
    # ========================================================

    update_sensor_data(

        temperature,

        humidity,

        soil,

        soilRaw,

        mq2,

        mq135
    )


    # ========================================================
    # SUCCESS MESSAGE
    # ========================================================

    if DEBUG:

        print(
            "[AgriSense] "
            "Sensor data updated successfully."
        )

        print(
            f"[AgriSense] "
            f"T={temperature}°C "
            f"H={humidity}% "
            f"Soil={soil}% "
            f"MQ2={mq2} "
            f"MQ135={mq135}"
        )


# ============================================================
# SENSOR READER LOOP
# ============================================================

def sensor_loop():

    global latest_sensor_data


    while True:

        serial_connection = None


        try:

            # ==================================================
            # CONNECT
            # ==================================================

            if DEBUG:

                print(
                    f"[AgriSense] Connecting to "
                    f"{SERIAL_PORT}..."
                )


            serial_connection = serial.Serial(

                port=SERIAL_PORT,

                baudrate=BAUD_RATE,

                timeout=2
            )


            # ------------------------------------------------
            # Arduino Nano resets when Serial opens
            # ------------------------------------------------

            time.sleep(2)


            if DEBUG:

                print(
                    f"[AgriSense] Connected to "
                    f"{SERIAL_PORT}"
                )


            # ==================================================
            # CONTINUOUS READ
            # ==================================================

            while True:

                raw_line = (
                    serial_connection
                    .readline()
                )


                if not raw_line:

                    continue


                line = (
                    raw_line
                    .decode(
                        "utf-8",
                        errors="ignore"
                    )
                    .strip()
                )


                process_serial_line(
                    line
                )


        # ========================================================
        # SERIAL ERROR
        # ========================================================

        except SerialException as e:

            if DEBUG:

                print(
                    f"[AgriSense] "
                    f"Serial error: {e}"
                )


            with data_lock:

                latest_sensor_data = {

                    "status":
                        "offline",

                    "temperature":
                        None,

                    "temperature_unit":
                        "°C",

                    "humidity":
                        None,

                    "humidity_unit":
                        "%",

                    "soil":
                        None,

                    "soilRaw":
                        None,

                    "mq2":
                        None,

                    "mq135":
                        None,

                    "last_update":
                        time.time(),

                    "message":
                        f"Arduino unavailable: {e}"
                }


            # ------------------------------------------------
            # Retry connection
            # ------------------------------------------------

            time.sleep(3)


        # ========================================================
        # OTHER ERROR
        # ========================================================

        except Exception as e:

            if DEBUG:

                print(
                    f"[AgriSense] "
                    f"Unexpected error: {e}"
                )


            with data_lock:

                latest_sensor_data = {

                    "status":
                        "error",

                    "temperature":
                        None,

                    "temperature_unit":
                        "°C",

                    "humidity":
                        None,

                    "humidity_unit":
                        "%",

                    "soil":
                        None,

                    "soilRaw":
                        None,

                    "mq2":
                        None,

                    "mq135":
                        None,

                    "last_update":
                        time.time(),

                    "message":
                        str(e)
                }


            time.sleep(3)


        # ========================================================
        # CLOSE SERIAL
        # ========================================================

        finally:

            if serial_connection is not None:

                try:

                    serial_connection.close()

                except Exception:

                    pass


# ============================================================
# START SENSOR READER
# ============================================================

_sensor_thread = None


def start_sensor_reader():

    """
    Start sensor reader in background thread.
    """

    global _sensor_thread


    # --------------------------------------------------------
    # Prevent duplicate threads
    # --------------------------------------------------------

    if (
        _sensor_thread is not None
        and
        _sensor_thread.is_alive()
    ):

        if DEBUG:

            print(
                "[AgriSense] "
                "Sensor reader already running."
            )


        return _sensor_thread


    # --------------------------------------------------------
    # Create thread
    # --------------------------------------------------------

    _sensor_thread = threading.Thread(

        target=sensor_loop,

        daemon=True,

        name="AgriSenseSensorReader"
    )


    _sensor_thread.start()


    if DEBUG:

        print(
            "[AgriSense] "
            "Sensor reader started."
        )


    return _sensor_thread


# ============================================================
# DIRECT TEST
# ============================================================

if __name__ == "__main__":

    print(
        "=" * 60
    )

    print(
        "       AGRISENSE SENSOR READER"
    )

    print(
        "=" * 60
    )

    print(
        f"Port: {SERIAL_PORT}"
    )

    print(
        f"Baud: {BAUD_RATE}"
    )

    print()


    # --------------------------------------------------------
    # Start reader
    # --------------------------------------------------------

    start_sensor_reader()


    try:

        while True:

            time.sleep(3)


            print(
                "[Current Data]",
                get_sensor_data()
            )


    except KeyboardInterrupt:

        print(
            "\nAgriSense sensor reader stopped."
        )