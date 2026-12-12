"""
AgriSense - Pepper Bell Disease Image Prediction
------------------------------------------------
Model:
    MobileNetV3Small

Input:
    Any leaf image

Output:
    Predicted disease + confidence
"""

import os
import sys
import json
import numpy as np
import tensorflow as tf
from PIL import Image


# ============================================================
# CONFIGURATION
# ============================================================

BASE_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

MODEL_PATH = os.path.join(
    BASE_DIR,
    "models",
    "agrisense_mobilenetv3_best.keras"
)

CLASS_NAMES_PATH = os.path.join(
    BASE_DIR,
    "models",
    "class_names.json"
)

IMAGE_SIZE = (224, 224)


# ============================================================
# DISEASE INFORMATION
# ============================================================

DISEASE_INFO = {
    "PepperBell_Bacterial Spot": {
        "name": "Bacterial Spot",
        "status": "DISEASE DETECTED"
    },

    "PepperBell_Cercospora Leaf Spot": {
        "name": "Cercospora Leaf Spot",
        "status": "DISEASE DETECTED"
    },

    "PepperBell_Healthy": {
        "name": "Healthy Plant",
        "status": "HEALTHY"
    },

    "PepperBell_Leaf Curl": {
        "name": "Leaf Curl",
        "status": "DISEASE DETECTED"
    },

    "PepperBell_Nutrition Deficiency": {
        "name": "Nutrition Deficiency",
        "status": "POSSIBLE DEFICIENCY"
    },

    "PepperBell_Powdery Mildew": {
        "name": "Powdery Mildew",
        "status": "DISEASE DETECTED"
    }
}


# ============================================================
# LOAD CLASS NAMES
# ============================================================

def load_class_names():

    if not os.path.exists(CLASS_NAMES_PATH):
        print("ERROR: class_names.json not found.")
        print(CLASS_NAMES_PATH)
        sys.exit(1)

    with open(CLASS_NAMES_PATH, "r", encoding="utf-8") as f:
        data = json.load(f)

    # Supports either:
    # ["class1", "class2", ...]
    # or {"0": "class1", "1": "class2", ...}

    if isinstance(data, list):
        return data

    if isinstance(data, dict):
        try:
            return [
                data[str(i)]
                for i in range(len(data))
            ]
        except KeyError:
            return list(data.values())

    print("ERROR: Invalid class_names.json format.")
    sys.exit(1)


# ============================================================
# LOAD MODEL
# ============================================================

def load_model():

    if not os.path.exists(MODEL_PATH):
        print("ERROR: Model not found.")
        print(MODEL_PATH)
        sys.exit(1)

    print("Loading AgriSense AI model...")

    model = tf.keras.models.load_model(
        MODEL_PATH,
        compile=False
    )

    print("Model loaded successfully.\n")

    return model


# ============================================================
# LOAD IMAGE
# ============================================================

def load_image(image_path):

    if not os.path.exists(image_path):
        print("ERROR: Image not found:")
        print(image_path)
        sys.exit(1)

    try:

        image = Image.open(image_path)

        # Convert to RGB
        image = image.convert("RGB")

        # Resize to model input size
        image = image.resize(
            IMAGE_SIZE,
            Image.Resampling.LANCZOS
        )

        # Convert to numpy
        image_array = np.array(image)

        # Convert to float32
        image_array = image_array.astype(np.float32)

        # Add batch dimension
        image_array = np.expand_dims(
            image_array,
            axis=0
        )

        return image_array

    except Exception as e:

        print("ERROR: Could not process image.")
        print(e)
        sys.exit(1)


# ============================================================
# PREDICTION
# ============================================================

def predict(model, image_array, class_names):

    predictions = model.predict(
        image_array,
        verbose=0
    )

    probabilities = predictions[0]

    predicted_index = int(
        np.argmax(probabilities)
    )

    predicted_class = class_names[predicted_index]

    confidence = float(
        probabilities[predicted_index] * 100
    )

    return predicted_class, confidence, probabilities


# ============================================================
# MAIN
# ============================================================

def main():

    print("=" * 65)
    print("             AGRISENSE AI LEAF DIAGNOSIS")
    print("=" * 65)

    # Check command-line argument

    if len(sys.argv) != 2:

        print("\nUsage:")

        print(
            'python .\\src\\predict_image.py '
            '"C:\\path\\to\\leaf.jpg"'
        )

        print("\nExample:")

        print(
            'python .\\src\\predict_image.py '
            '"C:\\Users\\UJJWAL\\Desktop\\leaf.jpg"'
        )

        sys.exit(1)

    image_path = sys.argv[1]

    # Load class names

    class_names = load_class_names()

    print("\nClasses:")

    for i, name in enumerate(class_names):
        print(f"  {i}: {name}")

    # Load model

    print()

    model = load_model()

    # Load image

    print("Processing image:")
    print(image_path)

    image_array = load_image(image_path)

    # Predict

    predicted_class, confidence, probabilities = predict(
        model,
        image_array,
        class_names
    )

    # Disease information

    info = DISEASE_INFO.get(
        predicted_class,
        {
            "name": predicted_class,
            "status": "UNKNOWN"
        }
    )

    # ========================================================
    # RESULT
    # ========================================================

    print("\n")
    print("=" * 65)
    print("                    AI RESULT")
    print("=" * 65)

    print(
        f"\nPrediction : {info['name']}"
    )

    print(
        f"Status     : {info['status']}"
    )

    print(
        f"Confidence : {confidence:.2f}%"
    )

    # ========================================================
    # ALL CLASS PROBABILITIES
    # ========================================================

    print("\n" + "-" * 65)
    print("CLASS PROBABILITIES")
    print("-" * 65)

    sorted_results = sorted(
        zip(class_names, probabilities),
        key=lambda x: x[1],
        reverse=True
    )

    for class_name, probability in sorted_results:

        display_name = DISEASE_INFO.get(
            class_name,
            {"name": class_name}
        )["name"]

        print(
            f"{display_name:<30} "
            f"{probability * 100:>7.2f}%"
        )

    # ========================================================
    # CONFIDENCE INTERPRETATION
    # ========================================================

    print("\n" + "-" * 65)

    if confidence >= 90:
        print("Confidence level: VERY HIGH")

    elif confidence >= 75:
        print("Confidence level: HIGH")

    elif confidence >= 60:
        print("Confidence level: MODERATE")

    else:
        print("Confidence level: LOW")

    print("-" * 65)

    print("\nAgriSense image analysis complete.")
    print("=" * 65)


# ============================================================
# RUN
# ============================================================

if __name__ == "__main__":
    main()