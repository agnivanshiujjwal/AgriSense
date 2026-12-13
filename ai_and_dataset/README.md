# AgriSense AI System

This directory contains the crop disease detection software, sensor integration code, machine-learning scripts, and web interface.

## Project structure

- `api/` - FastAPI backend
- `models/` - Trained machine-learning models
- `sensors/` - Arduino and ESP32 firmware
- `src/` - Dataset processing and training scripts
- `website/` - Web frontend
- `data/` - Dataset files (excluded from Git)

---

# 🧠 AI Model Performance

AgriSense uses **MobileNetV3Small** for Capsicum leaf disease classification.

### Model Specifications

| Parameter | Value |
|---|---|
| Architecture | MobileNetV3Small |
| Input Resolution | 224 × 224 × 3 |
| Output Classes | 6 |
| Training Epochs | 21 |
| Final Training Accuracy | 98.66% |
| Best Validation Accuracy | 99.02% |
| Framework | TensorFlow 2.21.0 |

### 📈 Training Accuracy

![AgriSense Accuracy Graph](ai_and_dataset/results/accuracy_graph.png)

*Comparison of training and validation accuracy across 21 epochs.*

### 📉 Training Loss

![AgriSense Loss Graph](ai_and_dataset/results/loss_graph.png)

*Training and validation loss throughout the training process.*

### 🔬 Model Information

- Model: `agrisense_mobilenetv3_best.keras`
- Class mapping: `class_names.json`
- Training history: `training_history.json`
- Model input: RGB image (224 × 224)
- Classification: Six Capsicum leaf categories

**Note:** Validation accuracy represents performance on the validation dataset, not an independently verified test-set accuracy.

## Run the backend

From this directory:

python -m uvicorn api.main:app --host 127.0.0.1 --port 8000 --reload

## Run the frontend

Open another terminal:

cd website
python -m http.server 5500

Open http://127.0.0.1:5500 in your browser.

## Notes

Install the required Python dependencies before running the project.
Large raw and processed datasets are excluded from this repository.
