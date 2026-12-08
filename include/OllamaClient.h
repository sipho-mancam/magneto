#pragma once

#include <string>
#include <vector>
#include <functional>
#include <memory>
#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <nlohmann/json.hpp>

namespace magneto {

/**
 * @brief Client for interacting with the Ollama API.
 * 
 * Supports chat, generation, embedding, and model management.
 * Provides support for streaming responses.
 */
class OllamaClient : public QObject {
    Q_OBJECT

public:
    using JSON = nlohmann::json;
    using Callback = std::function<void(const JSON&)>;
    using ErrorCallback = std::function<void(const std::string&)>;
    using StreamCallback = std::function<void(const JSON&)>;

    /**
     * @brief Construct a new Ollama Client object.
     * @param baseUrl The base URL of the Ollama server (e.g., "http://localhost:11434").
     * @param parent Parent QObject for Qt memory management.
     */
    explicit OllamaClient(const std::string& baseUrl, QObject* parent = nullptr);
    ~OllamaClient() override;

    /**
     * @brief Sends a chat request to the /api/chat endpoint.
     * @param model The model to use.
     * @param messages A JSON array of message objects.
     * @param stream Whether to stream the response.
     * @param onComplete Callback when the full response is received.
     * @param onStream Callback for each chunk of the streamed response.
     * @param onError Callback for errors.
     */
    void chat(const std::string& model, 
              const JSON& messages, 
              bool stream, 
              Callback onComplete, 
              StreamCallback onStream,
              ErrorCallback onError);

    /**
     * @brief Sends a generation request to the /api/generate endpoint.
     * @param model The model to use.
     * @param prompt The prompt to generate from.
     * @param stream Whether to stream the response.
     * @param onComplete Callback when the full response is received.
     * @param onStream Callback for each chunk of the streamed response.
     * @param onError Callback for errors.
     */
    void generate(const std::string& model, 
                  const std::string& prompt, 
                  bool stream, 
                  Callback onComplete, 
                  StreamCallback onStream,
                  ErrorCallback onError);

    /**
     * @brief Lists available models via the /api/tags endpoint.
     * @param onComplete Callback with the JSON response.
     * @param onError Callback for errors.
     */
    void listModels(Callback onComplete, ErrorCallback onError);

    /**
     * @brief Gets embeddings for a prompt via the /api/embeddings endpoint.
     * @param model The model to use.
     * @param prompt The text to embed.
     * @param onComplete Callback with the JSON response.
     * @param onError Callback for errors.
     */
    void getEmbeddings(const std::string& model, 
                      const std::string& prompt, 
                      Callback onComplete, 
                      ErrorCallback onError);

    /**
     * @brief Pulls a model via the /api/pull endpoint.
     * @param model The model name to pull.
     * @param onComplete Callback when finished.
     * @param onStream Callback for progress updates.
     * @param onError Callback for errors.
     */
    void pullModel(const std::string& model, 
                   Callback onComplete, 
                   StreamCallback onStream,
                   ErrorCallback onError);

    /**
     * @brief Deletes a model via the /api/delete endpoint.
     * @param model The model name to delete.
     * @param onComplete Callback when finished.
     * @param onError Callback for errors.
     */
    void deleteModel(const std::string& model, 
                     Callback onComplete, 
                     ErrorCallback onError);

    /**
     * @brief Gets model information via the /api/show endpoint.
     * @param model The model name.
     * @param onComplete Callback with the JSON response.
     * @param onError Callback for errors.
     */
    void showModel(const std::string& model, 
                   Callback onComplete, 
                   ErrorCallback onError);

private:
    std::string m_baseUrl;
    QNetworkAccessManager* m_networkManager;

    void sendRequest(const std::string& endpoint, 
                     const JSON& body, 
                     bool stream,
                     Callback onComplete, 
                     StreamCallback onStream,
                     ErrorCallback onError);
};

} // namespace magneto
