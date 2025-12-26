# MNIST Serial Protocol Specification

This document describes the serial communication protocol between the host PC and STM32H753ZI for MNIST inference.

## Overview

```
+----------+                    +-------------+
|  Host PC |  <-- UART 115200 -->  | STM32H753ZI |
| (Python) |                    |   (MLP/CNN) |
+----------+                    +-------------+
```

## Communication Settings

| Parameter | Value |
|-----------|-------|
| Baud Rate | 115200 |
| Data Bits | 8 |
| Stop Bits | 1 |
| Parity | None |
| Flow Control | None |
| Line Ending | `\r\n` (CRLF) |

## Command Reference

### PING - Connection Test

Tests if the device is connected and responsive.

**Request:**
```
PING
```

**Response:**
```
PONG
```

---

### INFO - Get Device Information

Returns model type and configuration.

**Request:**
```
INFO
```

**Response (MLP):**
```
OK:INFO:model=MNIST-MLP,layers=784/128/64/10,version=1.0
```

**Response (CNN):**
```
OK:INFO:model=MNIST-CNN,conv=[8,16],fc=32,output=10,version=1.0
```

---

### INFER - Run Inference

Runs inference on a 28x28 MNIST image.

**Request:**
```
INFER <784 comma-separated float values>
```

- Input: 784 normalized float values (-0.4242 to 2.8215 after MNIST normalization)
- Values should be in row-major order (flattened 28x28 image)

**Response (Success):**
```
OK:INFER:action=<digit>,conf=<confidence>,time_us=<microseconds>
```

| Field | Type | Description |
|-------|------|-------------|
| action | int (0-9) | Predicted digit |
| conf | float | Confidence (0.0-1.0) |
| time_us | uint32 | Inference time in microseconds |

**Example:**
```
Request:  INFER -0.4242,-0.4242,...,2.8215,...,-0.4242
Response: OK:INFER:action=7,conf=0.9823,time_us=1245
```

---

### BENCH - Run Benchmark

Runs multiple inference iterations with dummy input to measure performance.

**Request:**
```
BENCH <iterations>
```

- iterations: Number of inference runs (default: 100 if 0 or omitted)

**Response:**
```
OK:BENCH:iterations=<count>,avg_us=<average_microseconds>
```

**Example:**
```
Request:  BENCH 100
Response: OK:BENCH:iterations=100,avg_us=1156
```

---

## Error Codes

| Code | Name | Description | Cause |
|------|------|-------------|-------|
| E001 | Unknown Command | Command not recognized | Typo or unsupported command |
| E002 | Invalid Input Dimension | Input size mismatch | Expected 784 values, got different count |
| E003 | Inference Failed | NN inference error | Internal error (null pointer, etc.) |

**Error Response Format:**
```
ERR:<code>:<message>
```

**Examples:**
```
ERR:E001:Unknown command
ERR:E002:Invalid input dimension (got 100, expected 784)
ERR:E003:Inference failed
```

---

## Python Client Usage

### Using test_inference.py

```bash
# Basic usage (10 samples)
python scripts/test_inference.py --port /dev/tty.usbmodem* --samples 10

# With custom log file
python scripts/test_inference.py -p /dev/ttyACM0 -n 50 -l logs/my_test.txt

# Skip benchmark
python scripts/test_inference.py --no-bench
```

**Options:**

| Option | Short | Default | Description |
|--------|-------|---------|-------------|
| --port | -p | /dev/tty.usbmodem* | Serial port (glob pattern supported) |
| --samples | -n | 10 | Number of test samples |
| --log | -l | logs/inference_log_TIMESTAMP.txt | Log file path |
| --no-bench | - | false | Skip benchmark after inference |

### Log File Format

```
MNIST Inference Test Log
========================

Timestamp: 20241226_120000
Device: OK:INFO:model=MNIST-MLP,layers=784/128/64/10,version=1.0
Samples: 10

Results:
------------------------------------------------------------
[  1] Label=7, Pred=7, Conf=0.9823, Time=1245us [OK]
[  2] Label=2, Pred=2, Conf=0.9567, Time=1198us [OK]
[  3] Label=1, Pred=1, Conf=0.9912, Time=1201us [OK]
...
------------------------------------------------------------

Summary:
  Accuracy: 10/10 (100.0%)
  Average time: 1215.3 us

Benchmark:
  Iterations: 100
  Average time: 1156 us
```

---

## Data Flow

### Input Preprocessing (Python side)

```python
from torchvision import transforms

transform = transforms.Compose([
    transforms.ToTensor(),           # [0, 255] -> [0.0, 1.0]
    transforms.Normalize(
        (0.1307,),                   # MNIST mean
        (0.3081,)                    # MNIST std
    ),
])

# Result: normalized values roughly in range [-0.4242, 2.8215]
```

### Inference Pipeline (STM32 side)

```
Input (784 floats)
       |
       v
  [MLP Model]              [CNN Model]
  FC1: 784 -> 128          Conv1: 1x28x28 -> 8x26x26
  ReLU                     ReLU + MaxPool -> 8x13x13
  FC2: 128 -> 64           Conv2: 8x13x13 -> 16x11x11
  ReLU                     ReLU + MaxPool -> 16x5x5
  FC3: 64 -> 10            Flatten -> 400
  Softmax                  FC1: 400 -> 32, ReLU
       |                   FC2: 32 -> 10, Softmax
       v                          |
  Output (10 floats)              v
       |                   Output (10 floats)
       v
  argmax -> predicted digit
  max value -> confidence
```

---

## Implementation Files

| Component | File |
|-----------|------|
| STM32 Main | `firmware/app/src/main_mnist.c` |
| MLP Inference | `firmware/lib/nn_inference/nn_inference_mlp.c` |
| CNN Inference | `firmware/lib/nn_inference/nn_inference_cnn.c` |
| Layer Operations | `firmware/lib/nn_inference/nn_layers.h` |
| Python Client | `scripts/test_inference.py` |

---

## Revision History

| Version | Date | Changes |
|---------|------|---------|
| 1.0 | 2024-12-26 | Initial specification |
