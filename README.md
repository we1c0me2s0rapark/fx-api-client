
# FX API Client

A standalone C++ application demonstrating API integration,
HTTP communication, JSON parsing, and error handling.

## Overview

This project implements a simplified foreign exchange (FX)
API client using modern C++.

The application demonstrates:

- HTTP GET requests using libcurl
- API response validation
- JSON parsing
- Error handling
- Resource management using modern C++

## Technologies

- C++17
- CMake
- libcurl
- RapidJSON

## Project Structure

```text
fx-api-client/
├── .devcontainer/
│   └── devcontainer.json
├── include/
│   └── api_client.h
├── src/
│   └── main.cpp
├── CMakeLists.txt
├── README.md
└── .gitignore
```

## Build

```bash
cmake -S . -B build
cmake --build build
```

## Run

```bash
./build/fx_api_client
```

## Project Goals

- Demonstrate practical C++ development
- Integrate with an external API
- Implement robust response handling
- Apply clean and maintainable coding practices

## Author Contributions

This is an independently implemented demonstration project
based on engineering concepts and experience gained through
previous API integration work.

It does not contain proprietary source code or
company-specific implementation details.
