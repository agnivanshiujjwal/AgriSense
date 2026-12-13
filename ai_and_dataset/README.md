# 🌱 AgriSense AI
### AI-Based Crop Disease Early Warning & Smart Field Monitoring System

<p align="center">
  <strong>Science • Artificial Intelligence • Agriculture • Sustainability</strong>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/AI-MobileNetV3Small-brightgreen" />
  <img src="https://img.shields.io/badge/Framework-TensorFlow-orange" />
  <img src="https://img.shields.io/badge/Backend-FastAPI-blue" />
  <img src="https://img.shields.io/badge/Hardware-ESP32-red" />
  <img src="https://img.shields.io/badge/Status-Prototype-success" />
</p>

---

## 📌 Project Overview

**AgriSense AI** is an AI-powered agricultural monitoring and crop disease early warning system designed to help farmers monitor crop health and environmental conditions.

The system combines machine learning, image processing, IoT sensors, and an interactive web dashboard to support early identification of crop diseases and changing field conditions.

The current prototype focuses on **Capsicum (Bell Pepper / Shimla Mirch)**.

AgriSense is designed to:

- Identify possible crop diseases using leaf images.
- Monitor environmental conditions through IoT sensors.
- Provide AI-based crop health predictions.
- Display field sensor readings through a web interface.
- Support informed agricultural decision-making.

The goal is early warning and monitoring, not automatic pesticide spraying.

---

## 🎯 Problem Statement

Farmers often face difficulties identifying crop diseases at an early stage and continuously monitoring environmental conditions.

Late identification of crop diseases can affect crop productivity and increase agricultural losses.

AgriSense aims to address these challenges through an integrated AI and IoT-based monitoring platform.

## 💡 Project Objectives

1. Develop an AI model for Capsicum leaf disease classification.
2. Build an IoT-based environmental monitoring system.
3. Integrate AI predictions with a web dashboard.
4. Provide early warning information about potential crop health issues.
5. Develop an affordable and expandable agricultural technology prototype.

---

## 🏗️ System Architecture

AgriSense consists of three major components:

### 1. AI Disease Detection
- MobileNetV3Small architecture.
- Image-based disease classification.
- Six output classes.
- 224 × 224 RGB image input.

### 2. Environmental Monitoring
- ESP32-based sensor integration.
- Temperature and humidity monitoring.
- Soil moisture monitoring.
- Rain detection.
- Air-quality and gas sensor readings.

### 3. Web Platform
- Interactive dashboard.
- Leaf image upload.
- AI prediction display.
- Environmental sensor monitoring.
- Backend communication through FastAPI.

---

## 📂 Repository Structure

```text
AgriSense-Git/
│
├── AgriSense_Environmental_AI/
│   └── Environmental AI components
│
├── ai_and_dataset/
│   │
│   ├── api/
│   │   └── main.py
│   │
│   ├── data/
│   │   └── Dataset files
│   │
│   ├── models/
│   │   ├── agrisense_mobilenetv3_best.keras
│   │   ├── agrisense_mobilenetv3_final.keras
│   │   ├── class_names.json
│   │   └── training_history.json
│   │
│   ├── notebooks/
│   │
│   ├── sensors/
│   │   ├── arduino/
│   │   └── esp32/
│   │
│   ├── src/
│   │   └── Training and processing scripts
│   │
│   └── website/
│       └── Web frontend
│
├── docs/
│   └── Project documentation and images
│
├── run_agrisense.py
├── README.md
└── LICENSE
```

---

# 🧠 Artificial Intelligence System

## AI Model: MobileNetV3Small

AgriSense uses **MobileNetV3Small**, a lightweight convolutional neural network architecture designed for efficient image classification.

The model is trained to classify Capsicum leaf images into six categories.

### Model Specifications

| Parameter | Value |
|---|---|
| Architecture | MobileNetV3Small |
| Framework | TensorFlow |
| TensorFlow Version | 2.21.0 |
| Input Resolution | 224 × 224 |
| Input Channels | 3 (RGB) |
| Output Classes | 6 |
| Training Epochs | 21 |
| Best Model | agrisense_mobilenetv3_best.keras |
| Model Size | Approximately 4.38 MB |

## 🌿 Supported Disease Classes

The current model recognizes six categories:

| No. | Classification |
|---|---|
| 1 | Bacterial Spot |
| 2 | Cercospora Leaf Spot |
| 3 | Healthy |
| 4 | Leaf Curl |
| 5 | Nutrition Deficiency |
| 6 | Powdery Mildew |

The class mapping is stored in:

`ai_and_dataset/models/class_names.json`

---

# 📊 AI Model Performance

The following results are taken from the saved training history.

### Model Performance Summary

| Metric | Result |
|---|---:|
| Final Training Accuracy | 98.66% |
| Best Validation Accuracy | 99.02% |
| Training Epochs | 21 |
| Final Training Loss | 0.0299 |
| Final Validation Loss | 0.0340 |

### 📈 Training vs Validation Accuracy

![AgriSense Accuracy Graph](./ai_and_dataset/results/accuracy_graph.png)

*Training and validation accuracy across 21 epochs.*

### 📉 Training vs Validation Loss

![AgriSense Loss Graph](./ai_and_dataset/results/loss_graph.png)

*Training and validation loss across 21 epochs.*

### Model Files

| File | Purpose |
|---|---|
| `agrisense_mobilenetv3_best.keras` | Best saved model |
| `agrisense_mobilenetv3_final.keras` | Final saved model |
| `class_names.json` | Disease class mapping |
| `training_history.json` | Training metrics |

**Performance Note:** The reported 99.02% is the best validation accuracy recorded during training. It should not be interpreted as independently verified real-world accuracy or test-set accuracy.

---

# 🌦️ Environmental AI System

AgriSense also includes a separate environmental AI component.

The environmental system is designed to analyze field conditions using sensor readings.

### Environmental Parameters

- Temperature
- Humidity
- Soil moisture
- Rain detection
- Gas and air-quality sensor readings

### Environmental Machine Learning

The environmental component uses a Random Forest model.

Model file:

`AgriSense_Environmental_AI/environmental_random_forest.joblib`

The system is designed to classify environmental conditions into:

- LOW
- MEDIUM
- HIGH

These are model-based environmental classifications, not guaranteed predictions of crop disease.

---

# 🔌 Hardware & IoT Components

The hardware prototype uses ESP32-based electronics and environmental sensors.

### Main Hardware

| Component | Purpose |
|---|---|
| ESP32-WROOM-32 | Main microcontroller |
| ESP32-CAM | Planned leaf imaging integration |
| DHT11 | Temperature and humidity |
| DS18B20 | Temperature measurement |
| Soil Moisture Sensor | Soil moisture monitoring |
| Rain Sensor | Rain detection |
| MQ2 | Gas and smoke sensing |
| MQ135 | Air-quality sensing |
| Ultrasonic Sensor | Distance measurement |
| L298N | DC motor control |
| TFT Display | Local user interface |

Hardware integration and feature availability may vary between prototype versions.

---

# 🌐 Web Dashboard

AgriSense includes a web interface for interacting with the crop monitoring system.

### Main Features

- Leaf image scanning interface.
- AI disease prediction integration.
- Environmental monitoring section.
- Live field telemetry interface.
- AI prediction result display.

The frontend communicates with the FastAPI backend.

### Web Technology

- HTML
- CSS
- JavaScript
- Python
- FastAPI

---

# ⚙️ Installation & Setup

## 1. Clone the Repository

```bash
git clone https://github.com/agnivanshiujjwal/AgriSense.git
```

Navigate to the project:

```bash
cd AgriSense
```

## 2. Install Python Dependencies

Create a virtual environment:

```bash
python -m venv .venv
```

Activate it on Windows:

```powershell
.venv\Scripts\Activate.ps1
```

Install the required packages:

```bash
python -m pip install tensorflow fastapi uvicorn python-multipart pillow numpy matplotlib scikit-learn joblib
```

Additional dependencies may be required depending on the selected modules.

---

# 🚀 Running AgriSense

## 1. Run the AI Model

From the repository root:

```bash
python run_agrisense.py
```

This script:

1. Loads the trained MobileNetV3Small model.
2. Loads the disease class mapping.
3. Generates accuracy and loss graphs.
4. Allows selection of a Capsicum leaf image.
5. Performs image classification.
6. Displays the predicted class and confidence scores.

## 2. Run the FastAPI Backend

Open a new terminal from the repository root:

```bash
python -m uvicorn ai_and_dataset.api.main:app --host 127.0.0.1 --port 8000 --reload
```

Open API documentation:

http://127.0.0.1:8000/docs

## 3. Run the Website

Open another terminal:

```bash
cd ai_and_dataset/website
```

Start the frontend:

```bash
python -m http.server 5500
```

Open the website:

http://127.0.0.1:5500

**Important:** The backend must remain running for frontend API requests. The frontend API address and CORS configuration must match the backend deployment.

---

# 🧪 Testing & Validation

The current development workflow includes:

- Model loading verification.
- Input and output shape verification.
- Disease class mapping verification.
- Training history inspection.
- Accuracy graph generation.
- Loss graph generation.
- Leaf image prediction testing.
- Backend API testing.
- Frontend integration testing.

The training and validation metrics are preliminary model-development results. Independent field testing and an unseen test dataset are needed to establish real-world performance.

---

# 🌍 Sustainability & Agricultural Impact

AgriSense is designed around the theme of Science and Innovation for Sustainability.

Potential benefits include:

- Earlier awareness of possible crop diseases.
- Better visibility into environmental conditions.
- Support for data-informed agricultural decisions.
- Reduced dependence on continuous manual observation.
- A foundation for more efficient agricultural monitoring.

AgriSense does not replace agricultural experts or laboratory diagnosis.

---

# 🔮 Future Scope

Planned improvements include:

1. ESP32-CAM integration for leaf image capture.
2. Mobile-friendly AI dashboard.
3. Improved disease classification using additional field images.
4. Independent model testing and validation.
5. Historical sensor data visualization.
6. Improved environmental risk assessment.
7. Offline AI inference.
8. Multilingual farmer interface.
9. Expansion to additional crop varieties.

---

# ⚠️ Limitations

- The current disease model focuses on Capsicum.
- Validation accuracy does not establish field accuracy.
- Environmental sensor readings depend on sensor calibration and placement.
- Internet connectivity may be required for some dashboard functions.
- AI predictions should be treated as decision-support information, not definitive agricultural diagnoses.
- Hardware and software features are at different stages of prototype integration.

---

# 👨‍💻 Project Information

| Detail | Information |
|---|---|
| Project Name | AgriSense AI |
| Category | Artificial Intelligence & IoT |
| Primary Crop | Capsicum |
| AI Architecture | MobileNetV3Small |
| Environmental ML | Random Forest |
| Backend | FastAPI |
| Hardware Platform | ESP32 |
| Development Language | Python, C++, JavaScript |
| Project Status | Working Prototype |

---

# 📜 License

This project is distributed under the license included in the repository.

See the [LICENSE](LICENSE) file for details.

---

# 🙏 Acknowledgements

AgriSense is developed as a student-led science and innovation project focused on sustainable agriculture.

We acknowledge the open-source developers and communities behind TensorFlow, FastAPI, Python, ESP32 and the other technologies used in this project.

---

<p align="center">
  <strong>🌱 AgriSense AI — Smarter Monitoring for Sustainable Agriculture.</strong>
</p>
