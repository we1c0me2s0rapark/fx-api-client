
#pragma once

#include <iostream>
#include <string>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <mutex>
#include <ctime>
#include <sstream>
#include <iomanip>
#include <cstdint>

#include <curl/curl.h>
#include <nlohmann/json.hpp>

/**
 * @class ApiManager
 * @brief Manages HTTP requests to the FX rate API.
 *
 * Provides functionality to:
 * - Retrieve supported currency codes.
 * - Request historical exchange rates.
 * - Validate HTTP responses and API errors.
 * - Manage API configuration.
 *
 * Uses libcurl for HTTP communication and nlohmann::json
 * for JSON parsing.
 */

class ApiManager {
public:

    /**
     * @brief Represents the outcome of an API response verification.
     */
    enum class VerificationStatus {
        Success,        ///< HTTP request and API response are valid.
        Fatal,          ///< Non-recoverable error; retrying is unlikely to help.
        TransientError  ///< Temporary error; retrying may succeed.
    };


    /**
     * @brief Stores the configuration required to access the FX API.
     */
    struct ApiConfig {
        std::string rates_request_url;      ///< Base URL for FX rate requests.
        std::string currency_request_url;   ///< Endpoint for retrieving supported currencies.
        std::unordered_map<std::string, std::string> currencies;
    };

    /**
     * @brief Contains the result of an HTTP request.
     */
    struct ApiResponse {
        std::string endpoint;           ///< Requested URL.
        std::string body;               ///< Raw HTTP response body.
        CURLcode curl_code = CURLE_OK;  ///< Result returned by libcurl.
        long http_code = 0;             ///< HTTP response status code.
    };

    /**
     * @brief Defines HTTP status ranges and error classification.
     *
     * Separates successful responses from retryable errors
     * and permanent HTTP failures.
     */
    struct HttpStatus {

        static constexpr long SUCCESS_MIN = 200;
        static constexpr long SUCCESS_MAX = 300;

        static constexpr long REQUEST_TIMEOUT = 408;
        static constexpr long TOO_MANY_REQUESTS = 429;

        static constexpr long SERVER_ERROR_MIN = 500;
        static constexpr long SERVER_ERROR_MAX = 600;

        /**
         * @brief Checks whether the HTTP response indicates success.
         * @param code HTTP status code.
         * @return True if the status code belongs to the 2xx range.
         */
        static bool IsSuccess(long code) {
            return code >= SUCCESS_MIN && code < SUCCESS_MAX;
        }

        /**
         * @brief Determines whether an HTTP error may be temporary.
         * @param code HTTP status code.
         * @return True if the error is considered retryable.
         */
        static bool IsTransient(long code) {
            return code == REQUEST_TIMEOUT || code == TOO_MANY_REQUESTS ||
                  (code >= SERVER_ERROR_MIN && code < SERVER_ERROR_MAX);
        }
    };

public:
    /**
     * @brief Initialises the API manager.
     *
     * Stores the supplied API configuration and initialises
     * the libcurl easy handle.
     *
     * @param config API configuration.
     */
    explicit ApiManager(const ApiConfig& config)
        : api_config(config) {

        // Initialise libcurl globally before creating an easy handle
        // Global initialisation should ideally be managed centrally
        // if multiple ApiManager instances are expected
        const CURLcode init_code = curl_global_init(CURL_GLOBAL_DEFAULT);

        if (init_code != CURLE_OK) {
            print_error("Failed to initialise libcurl: ", curl_easy_strerror(init_code));
            return;
        }

        curl_ptr = curl_easy_init();

        if (!curl_ptr) {
            print_error("Failed to initialise CURL easy handle");
        }
    }
    
    ~ApiManager() {
        if (curl_ptr)  curl_easy_cleanup(curl_ptr);

        curl_global_cleanup();
    }

    // Prevent accidental copying of the CURL handle
    ApiManager(const ApiManager&) = delete;
    ApiManager& operator=(const ApiManager&) = delete;

public:

    /**
     * @brief Retrieves and stores supported currency codes.
     *
     * Sends a GET request to the currency endpoint and extracts
     * currency codes from the JSON response.
     *
     * @return True if at least one currency code was retrieved;
     *         otherwise false.
     */
    bool SetQuoteCurrencies() {

        quote_currencies.clear();

        if (!curl_ptr || api_config.currency_request_url.empty()) {
            print_error("Invalid currency API configuration");
            return false;
        }

        auto response = Get(api_config.currency_request_url);

        if (VerifyResponse(response) != VerificationStatus::Success) {
            return false;
        }

        auto document = GetResJson(*response);

        if (!document || !document->is_object()) {
            print_error("Invalid currency JSON response");
            return false;
        }

        for (const auto& [code, name] : document->items()) {

            // Only accept entries where the currency name is a string
            // The JSON object key represents the supported currency code
            if (name.is_string()) quote_currencies.insert(code);
        }

        return !quote_currencies.empty();
    }

    /**
     * @brief Returns the currently supported quote currencies.
     *
     * @return A copy of the supported currency code set.
     */
    std::unordered_set<std::string> GetQuoteCurrencies() const {
        return quote_currencies;
    }

    /**
     * @brief Parses an HTTP response body into a JSON document.
     *
     * @param response HTTP response to parse.
     * @return Parsed JSON document, or nullptr if parsing fails.
     */
    std::unique_ptr<nlohmann::json> GetResJson(const ApiResponse& response) const {

        try {
            return std::make_unique<nlohmann::json>(
                nlohmann::json::parse(response.body)
            );
        }
        catch (const nlohmann::json::parse_error& e) {

            // The response body is not valid JSON
            print_error("JSON parsing failed: ", e.what());
        }
        catch (const std::bad_alloc&) {

            // Memory allocation failed while creating the JSON document
            print_error("Failed to allocate JSON document");
        }

        return nullptr;
    }

    /**
     * @brief Retrieves an exchange rate for a specified currency pair.
     *
     * Constructs a historical FX rate endpoint using the requested
     * date, base currency and quote currency, then performs a GET request.
     *
     * @param config_bases Configured base currencies and their support status.
     * @param datetime Requested exchange-rate date.
     * @param base_currency Three-letter ISO 4217 base currency code.
     * @param quote_currency Three-letter ISO 4217 quote currency code.
     *
     * @return HTTP response, or nullptr if request preparation fails.
     */
    std::unique_ptr<ApiResponse> RetrieveFxRate(
        const std::unordered_map<std::string, bool>& config_bases,
        const std::tm* datetime,
        const std::string& base_currency,
        const std::string& quote_currency) {

        if (!datetime) {
            print_error("Datetime is nullptr");
            return nullptr;
        }

        if (quote_currency.empty()) {
            print_error("Quote currency is empty");
            return nullptr;
        }

        if (base_currency.empty()) {
            print_error("Base currency is empty");
            return nullptr;
        }

        if (!IsSupportiveBaseCurrency(config_bases, base_currency)) {
            print_error("Unsupported base currency: ", base_currency);
            return nullptr;
        }

        const std::string& quote = quote_currency;

        if (base_currency == quote) {
            print_error("Base and quote currencies must be different");
            return nullptr;
        }

        // Copy the supplied date to avoid modifying the caller's tm structure
        std::tm datetime_copy = *datetime;

        std::ostringstream date_stream;

        // Format the date according to the API's expected YYYY-MM-DD format
        date_stream << std::put_time(&datetime_copy, "%Y-%m-%d");

        const std::string date = date_stream.str();

        if (date.empty()) {
            print_error("Failed to format requested date");
            return nullptr;
        }

        // Construct endpoint
        const std::string endpoint =
            api_config.rates_request_url + "/" + url_encode(date) +
            "?base=" + url_encode(base_currency) +
            "&symbols=" + url_encode(quote);

        auto response = Get(endpoint);

        if (response) print_info("FX request completed");

        return response;
    }

    /**
     * @brief Validates an HTTP response and its API payload.
     *
     * Checks HTTP status, parses the response body and detects
     * API-level errors.
     *
     * @param response HTTP response to validate.
     * @return Success, Fatal or TransientError.
     */
    VerificationStatus VerifyResponse(const std::unique_ptr<ApiResponse>& response) const {

        if (!response) {
            print_error("Response is nullptr");
            return VerificationStatus::Fatal;
        }

        if (response->endpoint.empty()) {
            print_error("Response endpoint is empty");
            return VerificationStatus::Fatal;
        }

        // First, validate the transport layer
        // A libcurl error indicates that the HTTP request did not complete
        // successfully, so the response cannot be treated as valid
        if (response->curl_code != CURLE_OK) {
            print_warning("HTTP request failed: ", curl_easy_strerror(response->curl_code));
            return VerificationStatus::TransientError;
        }
        
        // Next, classify the HTTP status code
        // Server-side errors, timeouts and rate limiting may be recoverable
        const long status = response->http_code;

        if (HttpStatus::IsSuccess(status)) {
            // Continue with JSON validation
        }
        else if (HttpStatus::IsTransient(status)) {

            print_warning("Transient HTTP error: ", status);

            return VerificationStatus::TransientError;
        }
        else {

            print_error("HTTP error: ", status);

            return VerificationStatus::Fatal;
        }

        // Finally, inspect the JSON payload for API-level errors
        // A successful HTTP status does not necessarily mean the API operation succeeded
        auto document = GetResJson(*response);

        if (!document) {
            return VerificationStatus::Fatal;
        }

        if (document->is_object()) {

            if (document->contains("code") && document->contains("message")) {

                print_error("API error: ", document->dump());

                return VerificationStatus::Fatal;
            }

            if (document->contains("errorMessage")) {

                print_error("API error: ", (*document)["errorMessage"].dump());

                return VerificationStatus::Fatal;
            }
        }

        return VerificationStatus::Success;
    }

    /**
     * @brief Updates quote parameters for a specified base currency.
     *
     * @param base_currency Base currency code.
     * @param quote_params Associated quote currency parameters.
     */
    void UpdateApiConfigQuotes(
        const std::string& base_currency,
        const std::string& quote_params
    ) {

        // Protect configuration updates against concurrent access
        std::lock_guard<std::mutex> lock(config_mutex);

        api_config.currencies[base_currency] = quote_params;
    }

    /**
     * @brief Returns a copy of the current API configuration.
     *
     * @return Current API configuration.
     */
    ApiConfig GetApiConfig() const {

        std::lock_guard<std::mutex> lock(config_mutex);

        return api_config;
    }

    /**
     * @brief Displays the configured base currencies.
     */
    void CheckBaseCurrencies() const {

        std::lock_guard<std::mutex> lock(config_mutex);

        print_info("Checking configured base currencies...");

        for (const auto& config : api_config.currencies) {

            print_info("Base currency: ", config.first);
        }
    }

    /**
     * @brief Checks whether a base currency is supported.
     *
     * @param config_bases Configured base currencies and their status.
     * @param base_currency Currency code to check.
     * @return True if the currency is supported; otherwise false.
     */
    bool IsSupportiveBaseCurrency(
        const std::unordered_map<std::string, bool>& config_bases,
        const std::string& base_currency
    ) const {

        auto it = config_bases.find(base_currency);

        return it != config_bases.end() && it->second;
    }

private:

    /**
     * @brief Receives response data from libcurl.
     *
     * Appends incoming response data to the string supplied
     * through the user_data parameter.
     *
     * @param contents Pointer to the received response data.
     * @param size Size of an individual data element.
     * @param nmemb Number of data elements received.
     * @param user_data Pointer to the destination response string.
     * @return Number of bytes processed, or zero if processing fails.
     */
    static size_t WriteCallback(
        void* contents,
        size_t size,
        size_t nmemb,
        void* user_data) {

        // Prevent integer overflow when calculating the total response size
        if (size != 0 && nmemb > SIZE_MAX / size) return 0;

        const size_t total_size = size * nmemb;

        auto* body = static_cast<std::string*>(user_data);

        // Append received response data to the string provided through CURLOPT_WRITEDATA
        // Returning zero tells libcurl that the callback failed
        try {
            body->append(static_cast<char*>(contents), total_size);
        }
        catch (...) {
            return 0;
        }

        return total_size;
    }

    /**
     * @brief Executes an HTTP GET request using libcurl.
     *
     * @param endpoint Complete URL to request.
     * @return Response containing request status and response data,
     *         or nullptr if the CURL handle is unavailable.
     */
    std::unique_ptr<ApiResponse> Get(const std::string& endpoint) {

        if (!curl_ptr) {
            print_error("CURL is not initialised");
            return nullptr;
        }

        auto response = std::make_unique<ApiResponse>();

        response->endpoint = endpoint;

        curl_easy_reset(curl_ptr);

        // Configure the request URL and response callback
        curl_easy_setopt(curl_ptr,
            CURLOPT_URL,
            endpoint.c_str()
        );

        curl_easy_setopt(
            curl_ptr,
            CURLOPT_WRITEFUNCTION,
            WriteCallback
        );

        curl_easy_setopt(
            curl_ptr,
            CURLOPT_WRITEDATA,
            &response->body
        );

        // Redirect handling
        curl_easy_setopt(
            curl_ptr,
            CURLOPT_FOLLOWLOCATION,
            1L
        );

        curl_easy_setopt(
            curl_ptr,
            CURLOPT_MAXREDIRS,
            5L
        );

        // Prevent requests from waiting indefinitely
        curl_easy_setopt(
            curl_ptr,
            CURLOPT_CONNECTTIMEOUT,
            10L
        );

        curl_easy_setopt(
            curl_ptr,
            CURLOPT_TIMEOUT,
            30L
        );

        curl_easy_setopt(
            curl_ptr,
            CURLOPT_USERAGENT,
            "fx-api-client/1.0"
        );

        response->curl_code = curl_easy_perform(curl_ptr);

        if (response->curl_code == CURLE_OK) {

            curl_easy_getinfo(
                curl_ptr,
                CURLINFO_RESPONSE_CODE,
                &response->http_code
            );
        }

        return response;
    }

    /**
     * URL encodes a string using libcurl.
     */
    std::string url_encode(const std::string& value) const {

        if (!curl_ptr) return value;

        // Encode the supplied value using libcurl
        char* encoded = curl_easy_escape(
            curl_ptr,
            value.c_str(),
            static_cast<int>(value.length())
        );

        if (!encoded) return value;

        std::string result(encoded);

        // Release the memory allocated by curl_easy_escape()
        curl_free(encoded);

        return result;
    }

private:

    template<typename... Args>
    static void print_info(Args&&... args) {

        (std::cerr << ... << args) << '\n';
    }

    template<typename... Args>
    static void print_warning(Args&&... args) {

        std::cerr << "[WARNING] ";

        (std::cerr << ... << args) << '\n';
    }

    template<typename... Args>
    static void print_error(Args&&... args) {

        std::cerr << "[ERROR] ";

        (std::cerr << ... << args) << '\n';
    }

private:

    ApiConfig api_config;

    CURL* curl_ptr = nullptr;

    std::unordered_set<std::string> quote_currencies;

    mutable std::mutex config_mutex;
};
