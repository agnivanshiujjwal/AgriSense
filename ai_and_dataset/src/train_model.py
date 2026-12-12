import tensorflow as tf
from tensorflow.keras import layers, models
from tensorflow.keras.applications import MobileNetV3Small
from pathlib import Path
import numpy as np
import json

# ============================================================
# AgriSense - MobileNetV3Small Training
# ============================================================

BASE_DIR = Path(__file__).resolve().parent.parent

DATASET_DIR = (
    BASE_DIR
    / "data"
    / "processed"
    / "preprocessed_dataset"
)

MODEL_DIR = BASE_DIR / "models"
MODEL_DIR.mkdir(parents=True, exist_ok=True)

IMG_SIZE = (224, 224)
BATCH_SIZE = 32
SEED = 42
EPOCHS = 30

print("=" * 65)
print("AgriSense AI Model Training")
print("=" * 65)

print("\nTensorFlow :", tf.__version__)
print("Dataset    :", DATASET_DIR)
print("Image size :", IMG_SIZE)
print("Batch size :", BATCH_SIZE)

# ============================================================
# CHECK DATASET
# ============================================================

if not DATASET_DIR.exists():
    print("\n❌ Dataset not found.")
    raise SystemExit(1)

# ============================================================
# LOAD DATASETS
# ============================================================

print("\nLoading datasets...")

train_ds = tf.keras.utils.image_dataset_from_directory(
    DATASET_DIR / "train",
    image_size=IMG_SIZE,
    batch_size=BATCH_SIZE,
    label_mode="categorical",
    shuffle=True,
    seed=SEED
)

val_ds = tf.keras.utils.image_dataset_from_directory(
    DATASET_DIR / "val",
    image_size=IMG_SIZE,
    batch_size=BATCH_SIZE,
    label_mode="categorical",
    shuffle=False
)

test_ds = tf.keras.utils.image_dataset_from_directory(
    DATASET_DIR / "test",
    image_size=IMG_SIZE,
    batch_size=BATCH_SIZE,
    label_mode="categorical",
    shuffle=False
)

class_names = train_ds.class_names
NUM_CLASSES = len(class_names)

print("\nClasses:")
for i, name in enumerate(class_names):
    print(f"  {i}: {name}")

print("\nNumber of classes:", NUM_CLASSES)

# Save class names
with open(MODEL_DIR / "class_names.json", "w", encoding="utf-8") as f:
    json.dump(class_names, f, indent=4)

# ============================================================
# PERFORMANCE
# ============================================================

AUTOTUNE = tf.data.AUTOTUNE

train_ds = train_ds.prefetch(AUTOTUNE)
val_ds = val_ds.prefetch(AUTOTUNE)
test_ds = test_ds.prefetch(AUTOTUNE)

# ============================================================
# DATA AUGMENTATION
# ============================================================

augmentation = tf.keras.Sequential([
    layers.RandomFlip("horizontal"),
    layers.RandomRotation(0.08),
    layers.RandomZoom(0.15),
    layers.RandomContrast(0.10),
], name="data_augmentation")

# ============================================================
# CLASS WEIGHTS
# ============================================================

# Training counts from verified dataset
class_counts = {
    "PepperBell_Bacterial Spot": 2853,
    "PepperBell_Cercospora Leaf Spot": 1089,
    "PepperBell_Healthy": 1066,
    "PepperBell_Leaf Curl": 296,
    "PepperBell_Nutrition Deficiency": 310,
    "PepperBell_Powdery Mildew": 136,
}

total = sum(class_counts.values())

class_weight = {}

for index, class_name in enumerate(class_names):
    count = class_counts[class_name]

    weight = total / (
        NUM_CLASSES * count
    )

    class_weight[index] = weight

print("\nClass weights:")

for index, name in enumerate(class_names):
    print(
        f"  {name:<35} "
        f"{class_weight[index]:.4f}"
    )

# ============================================================
# MODEL
# ============================================================

print("\nBuilding MobileNetV3Small...")

base_model = MobileNetV3Small(
    input_shape=(224, 224, 3),
    include_top=False,
    weights="imagenet"
)

# Freeze pretrained layers initially
base_model.trainable = False

inputs = layers.Input(
    shape=(224, 224, 3)
)

x = augmentation(inputs)

# MobileNetV3 includes its own preprocessing
x = base_model(
    x,
    training=False
)

x = layers.GlobalAveragePooling2D()(x)

x = layers.Dropout(0.30)(x)

outputs = layers.Dense(
    NUM_CLASSES,
    activation="softmax"
)(x)

model = models.Model(
    inputs,
    outputs
)

# ============================================================
# COMPILE
# ============================================================

model.compile(
    optimizer=tf.keras.optimizers.Adam(
        learning_rate=0.001
    ),
    loss="categorical_crossentropy",
    metrics=[
        "accuracy"
    ]
)

print("\nModel summary:")
model.summary()

# ============================================================
# CALLBACKS
# ============================================================

best_model_path = (
    MODEL_DIR / "agrisense_mobilenetv3_best.keras"
)

callbacks = [

    tf.keras.callbacks.ModelCheckpoint(
        filepath=str(best_model_path),
        monitor="val_accuracy",
        save_best_only=True,
        mode="max",
        verbose=1
    ),

    tf.keras.callbacks.EarlyStopping(
        monitor="val_accuracy",
        patience=6,
        mode="max",
        restore_best_weights=True,
        verbose=1
    ),

    tf.keras.callbacks.ReduceLROnPlateau(
        monitor="val_loss",
        factor=0.3,
        patience=3,
        min_lr=1e-6,
        verbose=1
    )
]

# ============================================================
# TRAIN
# ============================================================

print("\n" + "=" * 65)
print("STARTING TRAINING")
print("=" * 65)

history = model.fit(
    train_ds,
    validation_data=val_ds,
    epochs=EPOCHS,
    class_weight=class_weight,
    callbacks=callbacks
)

# ============================================================
# SAVE HISTORY
# ============================================================

history_path = MODEL_DIR / "training_history.json"

with open(
    history_path,
    "w",
    encoding="utf-8"
) as f:

    json.dump(
        {
            key: [float(v) for v in values]
            for key, values in history.history.items()
        },
        f,
        indent=4
    )

# ============================================================
# TEST EVALUATION
# ============================================================

print("\n" + "=" * 65)
print("TEST EVALUATION")
print("=" * 65)

test_loss, test_accuracy = model.evaluate(
    test_ds,
    verbose=1
)

print(
    f"\nTest Loss     : {test_loss:.4f}"
)

print(
    f"Test Accuracy : {test_accuracy * 100:.2f}%"
)

# ============================================================
# SAVE FINAL MODEL
# ============================================================

final_model_path = (
    MODEL_DIR / "agrisense_mobilenetv3_final.keras"
)

model.save(final_model_path)

print("\n" + "=" * 65)
print("TRAINING COMPLETE")
print("=" * 65)

print("\nBest model:")
print(best_model_path)

print("\nFinal model:")
print(final_model_path)

print("\nClass names:")
print(MODEL_DIR / "class_names.json")

print("\nTraining history:")
print(history_path)

print("\n🚀 AgriSense model training finished!")