"""
============================================================
                    AGRISENSE AI API
============================================================

AI:
    MobileNetV3Small

ESP32:
    Live Sensors
    Motor Control
    Buzzer Control
    Light Control

Endpoints:
    GET  /
    GET  /health
    GET  /sensors
    GET  /diseases

    POST /predict

    POST /motor/forward
    POST /motor/backward
    POST /motor/left
    POST /motor/right
    POST /motor/stop
    POST /motor/speed

    POST /buzzer/on
    POST /buzzer/off

    POST /light/on
    POST /light/off
============================================================
"""

# ============================================================
# IMPORTS
# ============================================================

import os
import sys
import io
import json
import urllib.request
import urllib.error

import numpy as np

from PIL import Image

from fastapi import (
    FastAPI,
    UploadFile,
    File,
    HTTPException
)

from fastapi.middleware.cors import CORSMiddleware

from contextlib import asynccontextmanager


# ============================================================
# BASE DIRECTORY
# ============================================================

BASE_DIR = os.path.dirname(
    os.path.dirname(
        os.path.abspath(__file__)
    )
)

# ============================================================
# ESP32 CONFIGURATION
# ============================================================

ESP32_IP = "172.28.29.114"

ESP32_BASE_URL = f"http://{ESP32_IP}"

print()
print("ESP32 BASE URL:", ESP32_BASE_URL)


# ============================================================
# PYTHON PATH
# ============================================================

if BASE_DIR not in sys.path:
    sys.path.insert(0, BASE_DIR)


# ============================================================
# SRC PATH
# ============================================================

SRC_DIR = os.path.join(
    BASE_DIR,
    "src"
)

if SRC_DIR not in sys.path:
    sys.path.insert(0, SRC_DIR)


# ============================================================
# IMPORT AI SYSTEM
# ============================================================

try:

    from predict_image import (
        load_model,
        load_class_names,
        predict,
        DISEASE_INFO,
        IMAGE_SIZE
    )

except Exception as e:

    print()
    print("=" * 70)
    print("ERROR: Could not import AgriSense AI")
    print("=" * 70)
    print(e)
    print()

    raise


# ============================================================
# GLOBAL AI VARIABLES
# ============================================================

model = None
class_names = None


# ============================================================
# ESP32 SENSOR FUNCTION
# ============================================================

def get_esp32_sensors():

    """
    Get live sensor data directly from ESP32.

    ESP32 endpoint:
        GET /sensors
    """

    url = f"{ESP32_BASE_URL}/sensors"

    try:

        request = urllib.request.Request(
            url,
            method="GET"
        )

        with urllib.request.urlopen(
            request,
            timeout=3
        ) as response:

            raw_data = response.read().decode(
                "utf-8"
            )

            data = json.loads(raw_data)


        # ----------------------------------------------------
        # Add connection status
        # ----------------------------------------------------

        data["status"] = "online"

        data["message"] = "ESP32 connected"

        return data


    except urllib.error.URLError as e:

        return {

            "status": "offline",

            "message": f"ESP32 connection failed: {e}",

            "temperature": None,
            "humidity": None,
            "soil": None,
            "soilRaw": None,
            "leafRaw": None,
            "mq2": None,
            "mq135": None,
            "rainRaw": None,
            "ds18b20": None,

            "ultrasonic1": None,
            "ultrasonic2": None,
            "ultrasonic3": None,

            "motor": "UNKNOWN",
            "buzzer": False,
            "frontLight": False
        }


    except Exception as e:

        return {

            "status": "offline",

            "message": f"ESP32 sensor error: {e}",

            "temperature": None,
            "humidity": None,
            "soil": None,
            "soilRaw": None,
            "leafRaw": None,
            "mq2": None,
            "mq135": None,
            "rainRaw": None,
            "ds18b20": None,

            "ultrasonic1": None,
            "ultrasonic2": None,
            "ultrasonic3": None,

            "motor": "UNKNOWN",
            "buzzer": False,
            "frontLight": False
        }


# ============================================================
# ESP32 MOTOR FUNCTION
# ============================================================

def send_motor_command(command):

    """
    Send motor command to ESP32.

    Commands:
        forward
        backward
        left
        right
        stop
    """

    url = f"{ESP32_BASE_URL}/motor/{command}"

    try:

        request = urllib.request.Request(
            url,
            method="POST"
        )

        with urllib.request.urlopen(
            request,
            timeout=3
        ) as response:

            raw_data = response.read().decode(
                "utf-8"
            )

            try:

                return json.loads(raw_data)

            except json.JSONDecodeError:

                return {

                    "status": "ok",

                    "response": raw_data
                }


    except urllib.error.URLError as e:

        raise HTTPException(

            status_code=503,

            detail=f"ESP32 motor connection failed: {e}"
        )


    except Exception as e:

        raise HTTPException(

            status_code=500,

            detail=f"Motor command failed: {e}"
        )


# ============================================================
# ESP32 BUZZER FUNCTIONS
# ============================================================

def send_buzzer_command(command):

    """
    Send buzzer command to ESP32.

    Commands:
        on
        off
    """

    url = f"{ESP32_BASE_URL}/buzzer/{command}"

    try:

        request = urllib.request.Request(
            url,
            method="POST"
        )

        with urllib.request.urlopen(
            request,
            timeout=3
        ) as response:

            raw_data = response.read().decode(
                "utf-8"
            )

            try:

                return json.loads(raw_data)

            except json.JSONDecodeError:

                return {

                    "status": "ok",

                    "buzzer": command.upper(),

                    "response": raw_data
                }


    except urllib.error.URLError as e:

        raise HTTPException(

            status_code=503,

            detail=f"ESP32 buzzer connection failed: {e}"
        )


    except Exception as e:

        raise HTTPException(

            status_code=500,

            detail=f"Buzzer command failed: {e}"
        )


# ============================================================
# ESP32 LIGHT FUNCTIONS
# ============================================================

def send_light_command(command):

    """
    Send light command to ESP32.

    Commands:
        on
        off
    """

    url = f"{ESP32_BASE_URL}/light/{command}"

    try:

        request = urllib.request.Request(
            url,
            method="POST"
        )

        with urllib.request.urlopen(
            request,
            timeout=3
        ) as response:

            raw_data = response.read().decode(
                "utf-8"
            )

            try:

                return json.loads(raw_data)

            except json.JSONDecodeError:

                return {

                    "status": "ok",

                    "light": command.upper(),

                    "response": raw_data
                }


    except urllib.error.URLError as e:

        raise HTTPException(

            status_code=503,

            detail=f"ESP32 light connection failed: {e}"
        )


    except Exception as e:

        raise HTTPException(

            status_code=500,

            detail=f"Light command failed: {e}"
        )


# ============================================================
# FASTAPI LIFESPAN
# ============================================================

@asynccontextmanager
async def lifespan(app: FastAPI):

    global model
    global class_names

    print()
    print("=" * 70)
    print("                 AGRISENSE AI API")
    print("=" * 70)


    try:

        # ====================================================
        # LOAD CLASS NAMES
        # ====================================================

        print()
        print("[1/3] Loading class names...")

        class_names = load_class_names()

        print(
            f"      Loaded {len(class_names)} classes."
        )


        # ====================================================
        # LOAD MODEL
        # ====================================================

        print()
        print("[2/3] Loading AI model...")

        model = load_model()

        print(
            "      AI model loaded successfully."
        )


        # ====================================================
        # CHECK ESP32
        # ====================================================

        print()
        print("[3/3] Checking ESP32...")

        print(
            f"      ESP32: {ESP32_BASE_URL}"
        )

        esp32_test = get_esp32_sensors()

        print(
            f"      ESP32 status: "
            f"{esp32_test.get('status')}"
        )


        # ====================================================
        # READY
        # ====================================================

        print()
        print("=" * 70)
        print("              AGRISENSE AI READY")
        print("=" * 70)

        print()
        print("API:")
        print("http://127.0.0.1:8000")

        print()
        print("Docs:")
        print("http://127.0.0.1:8000/docs")

        print()
        print("ESP32:")
        print(ESP32_BASE_URL)

        print()
        print("Sensors:")
        print("/sensors")

        print()
        print("Motor:")
        print("/motor/forward")
        print("/motor/backward")
        print("/motor/left")
        print("/motor/right")
        print("/motor/stop")
        print("/motor/speed")

        print()
        print("Buzzer:")
        print("/buzzer/on")
        print("/buzzer/off")

        print()
        print("Light:")
        print("/light/on")
        print("/light/off")

        print()


    except Exception as e:

        print()
        print("=" * 70)
        print("ERROR: AGRISENSE AI FAILED TO START")
        print("=" * 70)

        print(e)

        print()

        raise


    yield


    # ========================================================
    # SHUTDOWN
    # ========================================================

    print()
    print("=" * 70)
    print("AgriSense AI API shutting down...")
    print("=" * 70)


# ============================================================
# CREATE FASTAPI APP
# ============================================================

app = FastAPI(

    title="AgriSense AI API",

    description=(
        "AgriSense AI disease detection, "
        "ESP32 live sensors and robot motor control."
    ),

    version="3.0.0",

    lifespan=lifespan
)


# ============================================================
# CORS
# ============================================================

app.add_middleware(

    CORSMiddleware,

    allow_origins=["*"],

    allow_credentials=False,

    allow_methods=["*"],

    allow_headers=["*"]
)


# ============================================================
# ROOT
# ============================================================

@app.get("/")
def root():

    return {

        "message":
            "AgriSense AI API is running",

        "status":
            "online",

        "version":
            "3.0.0",

        "ai":
            "MobileNetV3Small",

        "crop":
            "Pepper Bell / Shimla Mirch",

        "esp32":
            ESP32_BASE_URL,

        "endpoints": {

            "health":
                "/health",

            "sensors":
                "/sensors",

            "diseases":
                "/diseases",

            "prediction":
                "/predict",

            "motor_forward":
                "/motor/forward",

            "motor_backward":
                "/motor/backward",

            "motor_left":
                "/motor/left",

            "motor_right":
                "/motor/right",

            "motor_stop":
                "/motor/stop",

            "motor_speed":
                "/motor/speed",

            "buzzer_on":
                "/buzzer/on",

            "buzzer_off":
                "/buzzer/off",

            "light_on":
                "/light/on",

            "light_off":
                "/light/off"
        }
    }


# ============================================================
# HEALTH
# ============================================================

@app.get("/health")
def health():

    sensor_data = get_esp32_sensors()

    return {

        "status":
            "healthy",

        "ai_model_loaded":
            model is not None,

        "classes_loaded":
            class_names is not None,

        "esp32":
            ESP32_BASE_URL,

        "sensor_status":
            sensor_data.get("status"),

        "sensor_message":
            sensor_data.get("message")
    }


# ============================================================
# LIVE ESP32 SENSORS
# ============================================================

@app.get("/sensors")
def sensors():

    data = get_esp32_sensors()

    return {

        "success":
            data.get("status") == "online",

        "status":
            data.get("status"),

        "message":
            data.get("message"),

        "sensors": {

            "temperature":
                data.get("temperature"),

            "temperature_unit":
                "°C",

            "humidity":
                data.get("humidity"),

            "humidity_unit":
                "%",

            "soil":
                data.get("soil"),

            "soil_unit":
                "%",

            "soilRaw":
                data.get("soilRaw"),

            "leafRaw":
                data.get("leafRaw"),

            "mq2":
                data.get("mq2"),

            "mq2_unit":
                "raw",

            "mq135":
                data.get("mq135"),

            "mq135_unit":
                "raw",

            "rainRaw":
                data.get("rainRaw"),

            "ds18b20":
                data.get("ds18b20"),

            "ultrasonic1":
                data.get("ultrasonic1"),

            "ultrasonic2":
                data.get("ultrasonic2"),

            "ultrasonic3":
                data.get("ultrasonic3"),

            "motor":
                data.get("motor"),

            "buzzer":
                data.get("buzzer", False),

            "frontLight":
                data.get("frontLight", False)
        }
    }


# ============================================================
# MOTOR FORWARD
# ============================================================

@app.post("/motor/forward")
def motor_forward():

    return send_motor_command(
        "forward"
    )


# ============================================================
# MOTOR BACKWARD
# ============================================================

@app.post("/motor/backward")
def motor_backward():

    return send_motor_command(
        "backward"
    )


# ============================================================
# MOTOR LEFT
# ============================================================

@app.post("/motor/left")
def motor_left():

    return send_motor_command(
        "left"
    )


# ============================================================
# MOTOR RIGHT
# ============================================================

@app.post("/motor/right")
def motor_right():

    return send_motor_command(
        "right"
    )


# ============================================================
# MOTOR STOP
# ============================================================

@app.post("/motor/stop")
def motor_stop():

    return send_motor_command(
        "stop"
    )


# ============================================================
# MOTOR SPEED
# ============================================================

@app.post("/motor/speed")
def motor_speed(value: int):

    return send_motor_command(
        f"speed?value={value}"
    )


# ============================================================
# BUZZER ON
# ============================================================

@app.post("/buzzer/on")
def buzzer_on():

    return send_buzzer_command(
        "on"
    )


# ============================================================
# BUZZER OFF
# ============================================================

@app.post("/buzzer/off")
def buzzer_off():

    return send_buzzer_command(
        "off"
    )


# ============================================================
# LIGHT ON
# ============================================================

@app.post("/light/on")
def light_on():

    return send_light_command(
        "on"
    )


# ============================================================
# LIGHT OFF
# ============================================================

@app.post("/light/off")
def light_off():

    return send_light_command(
        "off"
    )


# ============================================================
# DISEASE LIST
# ============================================================

@app.get("/diseases")
def diseases():

    if class_names is None:

        raise HTTPException(

            status_code=503,

            detail="AI classes are not loaded."
        )


    result = []


    for class_name in class_names:

        info = DISEASE_INFO.get(

            class_name,

            {

                "name":
                    class_name,

                "status":
                    "UNKNOWN"
            }
        )


        result.append({

            "class":
                class_name,

            "name":
                info["name"],

            "status":
                info["status"]
        })


    return {

        "success":
            True,

        "count":
            len(result),

        "diseases":
            result
    }


# ============================================================
# AI IMAGE PREDICTION
# ============================================================

@app.post("/predict")
async def predict_image(

    file: UploadFile = File(...)
):

    # ========================================================
    # MODEL CHECK
    # ========================================================

    if model is None:

        raise HTTPException(

            status_code=503,

            detail="AI model is not loaded."
        )


    if class_names is None:

        raise HTTPException(

            status_code=503,

            detail="Class names are not loaded."
        )


    # ========================================================
    # FILE CHECK
    # ========================================================

    if not file.filename:

        raise HTTPException(

            status_code=400,

            detail="No filename provided."
        )


    allowed_types = {

        "image/jpeg",
        "image/png",
        "image/webp"
    }


    if file.content_type not in allowed_types:

        raise HTTPException(

            status_code=400,

            detail=(
                "Invalid image format. "
                "Use JPG, JPEG, PNG or WEBP."
            )
        )


    # ========================================================
    # READ IMAGE
    # ========================================================

    try:

        image_bytes = await file.read()

    except Exception as e:

        raise HTTPException(

            status_code=400,

            detail=f"Could not read image: {e}"
        )


    # ========================================================
    # SIZE CHECK
    # ========================================================

    MAX_FILE_SIZE = 10 * 1024 * 1024


    if len(image_bytes) > MAX_FILE_SIZE:

        raise HTTPException(

            status_code=400,

            detail="Maximum image size is 10 MB."
        )


    if len(image_bytes) == 0:

        raise HTTPException(

            status_code=400,

            detail="Uploaded image is empty."
        )


    # ========================================================
    # PROCESS IMAGE
    # ========================================================

    try:

        image = Image.open(
            io.BytesIO(image_bytes)
        )

        image = image.convert("RGB")

        image = image.resize(
            IMAGE_SIZE,
            Image.Resampling.LANCZOS
        )

        image_array = np.array(
            image,
            dtype=np.float32
        )

        image_array = np.expand_dims(
            image_array,
            axis=0
        )

    except Exception as e:

        raise HTTPException(

            status_code=400,

            detail=f"Could not process image: {e}"
        )


    # ========================================================
    # AI PREDICTION
    # ========================================================

    try:

        (
            predicted_class,
            confidence,
            probabilities
        ) = predict(

            model,

            image_array,

            class_names
        )

    except Exception as e:

        raise HTTPException(

            status_code=500,

            detail=f"AI prediction failed: {e}"
        )


    # ========================================================
    # DISEASE INFO
    # ========================================================

    info = DISEASE_INFO.get(

        predicted_class,

        {

            "name":
                predicted_class,

            "status":
                "UNKNOWN"
        }
    )


    # ========================================================
    # CONFIDENCE LEVEL
    # ========================================================

    if confidence >= 90:

        confidence_level = "VERY HIGH"

    elif confidence >= 75:

        confidence_level = "HIGH"

    elif confidence >= 60:

        confidence_level = "MODERATE"

    else:

        confidence_level = "LOW"


    # ========================================================
    # PROBABILITIES
    # ========================================================

    probabilities_result = {}


    for (

        class_name,

        probability

    ) in zip(

        class_names,

        probabilities
    ):

        display_name = DISEASE_INFO.get(

            class_name,

            {

                "name":
                    class_name
            }

        )["name"]


        probabilities_result[

            display_name

        ] = round(

            float(probability * 100),

            2
        )


    # ========================================================
    # ESP32 ENVIRONMENT
    # ========================================================

    sensor_data = get_esp32_sensors()


    # ========================================================
    # RESPONSE
    # ========================================================

    return {

        "success":
            True,

        "filename":
            file.filename,

        "prediction": {

            "class":
                predicted_class,

            "disease":
                info["name"],

            "status":
                info["status"],

            "confidence":
                round(
                    confidence,
                    2
                ),

            "confidence_level":
                confidence_level
        },

        "environment": {

            "temperature":
                sensor_data.get("temperature"),

            "humidity":
                sensor_data.get("humidity"),

            "soil":
                sensor_data.get("soil"),

            "soilRaw":
                sensor_data.get("soilRaw"),

            "leafRaw":
                sensor_data.get("leafRaw"),

            "mq2":
                sensor_data.get("mq2"),

            "mq135":
                sensor_data.get("mq135"),

            "rainRaw":
                sensor_data.get("rainRaw"),

            "ds18b20":
                sensor_data.get("ds18b20"),

            "sensor_status":
                sensor_data.get("status")
        },

        "probabilities":
            probabilities_result
    }


# ============================================================
# RUN DIRECTLY
# ============================================================

if __name__ == "__main__":

    import uvicorn

    uvicorn.run(

        "api.main:app",

        host="0.0.0.0",

        port=8000,

        reload=True
    )