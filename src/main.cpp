
#include <iostream>
#include <ctime>

#include "api_client.h"

int main() {

    // API configuration
    ApiManager::ApiConfig config;

    config.rates_request_url = "https://api.frankfurter.dev/v1";
    config.currency_request_url = "https://api.frankfurter.dev/v1/currencies";

    // Initialise API client
    ApiManager api(config);

    // Retrieve available currencies
    if (!api.SetQuoteCurrencies()) {
        std::cerr << "Failed to retrieve currencies\n";
        return 1;
    }

    const auto currencies = api.GetQuoteCurrencies();

    std::cout << "Available currencies: " << currencies.size() << '\n';

    // Request date (today)
    const std::time_t now = std::time(nullptr);

    std::tm request_date{};

#ifdef _WIN32
    localtime_s(&request_date, &now);
#else
    localtime_r(&now, &request_date);
#endif

    // Configure supported base currencies
    std::unordered_map<std::string, bool> supported_bases = {
        {"USD", true},
        {"EUR", true},
        {"GBP", true}
    };

    // Retrieve FX rates
    auto response = api.RetrieveFxRate(
        supported_bases,
        &request_date,
        "USD",
        "GBP"
    );

    if (!response) {
        std::cerr << "Failed to retrieve FX rates\n";
        return 1;
    }

    // Verify response
    if (api.VerifyResponse(response) !=
        ApiManager::VerificationStatus::Success) {

        std::cerr << "Invalid API response\n";
        return 1;
    }

    // Parse JSON response
    auto document = api.GetResJson(*response);

    if (!document) {
        std::cerr << "Failed to parse JSON\n";
        return 1;
    }

    std::cout << "\nFX API response:\n" << document->dump(4) << '\n';

    return 0;
}
