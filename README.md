
# FX API Client

A standalone C++ application demonstrating API integration, HTTP communication, JSON parsing, and error handling.

## Overview

This project implements a simplified foreign exchange (FX) API client using modern C++.

The application demonstrates:

- HTTP GET requests using libcurl
- API response validation
- JSON parsing
- Error handling and response classification
- Resource management using modern C++

## Technologies

- C++17
- CMake
- libcurl
- nlohmann/json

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

## Implementation

The API client is organised around an `ApiManager` class, which encapsulates API configuration, HTTP communication, response processing, and currency retrieval.

The implementation separates HTTP transport, JSON parsing, and response validation into distinct operations.

It also distinguishes between fatal and potentially transient errors to support different error-handling strategies.

## Author Contributions

I independently implemented the `ApiManager` class and the example application.

My direct contributions include:

- Designing the API manager class and its configuration structure.
- Implementing HTTP GET requests using libcurl.
- Constructing API endpoints and handling URL encoding.
- Retrieving and storing supported currency codes.
- Parsing JSON responses using nlohmann/json.
- Implementing HTTP response validation and API-level error detection.
- Classifying errors into successful, fatal, and transient outcomes.
- Managing resources using smart pointers and RAII.
- Implementing input validation and defensive error handling.
- Developing the example application to demonstrate API usage.

This is an independently implemented demonstration project based on engineering concepts and experience gained through previous API integration work.

It does not contain proprietary source code or company-specific implementation details.