
import json
import numpy as np
import tensorflow as tf
import matplotlib.pyplot as plt

from pathlib import Path
from PIL import Image
from tkinter import Tk, filedialog

# ==========================================
# AGRISENSE AI - MODEL RUNNER
# ==========================================

BASE = Path(__file__).resolve().parent
MODEL_PATH = BASE / "ai_and_dataset/models/agrisense_mobilenetv3_best.keras"
CLASS_PATH = BASE / "ai_and_dataset/models/class_names.json"
HISTORY_PATH = BASE / "ai_and_dataset/models/training_history.json"

RESULTS = BASE / "ai_and_dataset/results"
RESULTS.mkdir(parents=True, exist_ok=True)

print("\n================================")
print("       AGRISENSE AI SYSTEM")
print("================================")

# 1. Load model
print("\n[1] Loading AI model...")

model = tf.keras.models.load_model(MODEL_PATH)

print("MODEL LOADED SUCCESSFULLY")
print("Input:", model.input_shape)
print("Output:", model.output_shape)

# 2. Load classes
with open(CLASS_PATH, "r") as f:
    classes = json.load(f)

print("\n[2] Disease classes:")
for i, name in enumerate(classes):
    print(i + 1, name)

# 3. Load training history
with open(HISTORY_PATH, "r") as f:
    history = json.load(f)

epochs = range(1, len(history["accuracy"]) + 1)

# 4. Accuracy graph
plt.figure(figsize=(10, 6))

plt.plot(epochs, history["accuracy"],
         label="Training Accuracy", marker="o")

plt.plot(epochs, history["val_accuracy"],
         label="Validation Accuracy", marker="o")

plt.title("AgriSense - Model Accuracy")
plt.xlabel("Epoch")
plt.ylabel("Accuracy")
plt.legend()
plt.grid(True)

plt.savefig(RESULTS / "accuracy_graph.png", dpi=300)
plt.show()

# 5. Loss graph
plt.figure(figsize=(10, 6))

plt.plot(epochs, history["loss"],
         label="Training Loss", marker="o")

plt.plot(epochs, history["val_loss"],
         label="Validation Loss", marker="o")

plt.title("AgriSense - Model Loss")
plt.xlabel("Epoch")
plt.ylabel("Loss")
plt.legend()
plt.grid(True)

plt.savefig(RESULTS / "loss_graph.png", dpi=300)
plt.show()

print("\nGraphs saved successfully!")

# 6. Select leaf image
print("\n[3] Select a Capsicum leaf image...")

root = Tk()
root.withdraw()
root.attributes("-topmost", True)

image_path = filedialog.askopenfilename(
    title="Select Capsicum Leaf Image",
    filetypes=[
        ("Image files", "*.jpg *.jpeg *.png *.bmp")
    ]
)

root.destroy()

if not image_path:
    print("No image selected.")
    raise SystemExit

# 7. Image preprocessing
image = Image.open(image_path).convert("RGB")
image = image.resize((224, 224))

image_array = np.asarray(image, dtype=np.float32)
image_array = np.expand_dims(image_array, axis=0)

# MobileNetV3Small includes preprocessing
# when include_preprocessing=True (default).

# 8. Prediction
print("\n[4] Running AI prediction...")

predictions = model.predict(image_array, verbose=0)[0]

predicted_index = int(np.argmax(predictions))
predicted_class = classes[predicted_index]
confidence = float(predictions[predicted_index]) * 100

print("\n================================")
print("       PREDICTION RESULT")
print("================================")

print("Predicted Class:", predicted_class)
print(f"Confidence: {confidence:.2f}%")

print("\nTop 3 Predictions:")

for index in np.argsort(predictions)[::-1][:3]:
    print(
        f"{classes[index]}: "
        f"{predictions[index] * 100:.2f}%"
    )

print("\n================================")
print("       AGRISENSE AI COMPLETE")
print("================================")

print("\nResults folder:", RESULTS)
