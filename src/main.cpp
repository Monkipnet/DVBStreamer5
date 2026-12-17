#include <algorithm>
#include <atomic>
#include <iostream>
#include <thread>
#include <vector>
#include <boost/asio.hpp>
#if defined(__GLIBC__)
#include <malloc.h>
#endif

#include "ConfigManager.h"
#include "UdpInputFirewall.h"
#include "CardManager.h"
#include "TelegramNotifier.h"
#include "StreamManager.h"
#include "HttpServer.h"
#include "AppVersion.h"
#include "media/HardwareCiStream.h"
#include "media/HardwareCiArchive.h"

// Process composition: load durable configuration, apply fail-open host networking,
// initialize CA/notifications/stream orchestration, start the HTTP control plane,
// auto-start eligible channels and prewarm OnDemand DVB frontends in bounded
// background workers, then keep the shared Asio event loop alive. Slow tuner/network
// startup must never delay the Web UI.

int main(int argc, char* argv[]) {
    if (argc == 2 && std::string(argv[1]) == "--version") {
        std::cout << dvbstreamer5::app::kProductName
                  << " " << dvbstreamer5::app::kProgramVersion
                  << std::endl;
        return 0;
    }

#if defined(__GLIBC__)
    // Limit glibc allocator arenas for long-running network worker threads.
    // glibc otherwise creates many independent malloc arenas and keeps freed
    // pages cached in those arenas, which makes RSS look like a leak after
    // queue warm-up/reconnects.  A modest arena cap still gives enough allocator
    // concurrency for the actual CPU parallelism while reducing fragmentation.
    mallopt(M_ARENA_MAX, 16);
    mallopt(M_TRIM_THRESHOLD, 512 * 1024);
#endif
    std::cerr << dvbstreamer5::app::kProductName
              << " " << dvbstreamer5::app::kProgramVersion
              << " | support=" << dvbstreamer5::app::kSupportEmail << std::endl;
    std::cerr << "main() entered" << std::endl;

    std::cerr << "Native media engine initialized" << std::endl;

    ConfigManager configManager;
    if (!configManager.load()) {
        std::cerr << "Unable to load or create configuration." << std::endl;
        return 1;
    }

    std::cerr << "Config loaded: http_port=" << configManager.config.httpPort
              << " login=" << configManager.config.login << std::endl;

    std::string udpFilterError;
    if (!dvbstreamer5::network::UdpInputFirewall::apply(configManager.config, udpFilterError)) {
        std::cerr << "UDP INPUT FILTER startup apply failed (fail-open): "
                  << udpFilterError << std::endl;
    }

    CardManager::instance().configure(configManager.config.camClients);

    TelegramNotifier notifier(configManager);
    StreamManager streamManager(configManager, notifier);
    using namespace dvbstreamer5::media::hardware_ci;
    const char* camAlertEnv=std::getenv("DVBSTREAMER5_CAM_TELEGRAM");
    const bool camAlerts=camAlertEnv&&std::string(camAlertEnv)=="1";
    CamArchiveCollector camArchive(configManager.configDirectory(),[]{return StreamCam::monitoringReport();},
        [&notifier,camAlerts](const std::string& message){if(camAlerts)notifier.sendMessage(message);});

    boost::asio::io_context ioc;
    HttpServer server(ioc, configManager, streamManager);

    if (!server.start()) {
        std::cerr << "HTTP server start failed" << std::endl;
        return 1;
    }

    std::cerr << "HTTP server started" << std::endl;

    // V10.8.179: keep only the transponder layer warm for OnDemand DVB. This
    // runs after HTTP is already listening and never constructs service state,
    // reserves CA, decodes, transcodes or starts HLS while a tile is sleeping.
    std::thread standbyPrewarmWorker([&streamManager] {
        try {
            streamManager.prewarmOnDemandDvbInputs();
        } catch (const std::exception& ex) {
            std::cerr << "ONDEMAND STANDBY prewarm exception contained: "
                      << ex.what() << std::endl;
        } catch (...) {
            std::cerr << "ONDEMAND STANDBY prewarm unknown exception contained"
                      << std::endl;
        }
    });

    std::vector<StreamConfig> autoStartStreams;
    autoStartStreams.reserve(configManager.config.streams.size());
    for (const auto& stream : configManager.config.streams) {
        if (!stream.autoStart || stream.activationMode == "ondemand") {
            if (stream.autoStart && stream.activationMode == "ondemand") {
                std::cerr << "On-demand stream kept idle at startup: " << stream.id << std::endl;
            }
            continue;
        }
        autoStartStreams.push_back(stream);
    }

    std::vector<std::thread> startupWorkers;
    std::atomic<std::size_t> nextAutoStart{0};
    if (!autoStartStreams.empty()) {
        const unsigned int hardwareThreads = std::thread::hardware_concurrency();
        const std::size_t workerLimit = hardwareThreads > 0
            ? std::clamp<std::size_t>(hardwareThreads / 2U, 2U, 8U)
            : 4U;
        const std::size_t workerCount = std::min(workerLimit, autoStartStreams.size());
        std::cerr << "Parallel auto-start: streams=" << autoStartStreams.size()
                  << " workers=" << workerCount << std::endl;

        startupWorkers.reserve(workerCount);
        for (std::size_t worker = 0; worker < workerCount; ++worker) {
            startupWorkers.emplace_back([&streamManager, &autoStartStreams, &nextAutoStart, worker] {
                for (;;) {
                    const std::size_t index = nextAutoStart.fetch_add(1, std::memory_order_relaxed);
                    if (index >= autoStartStreams.size()) break;
                    const auto& stream = autoStartStreams[index];
                    std::cerr << "Auto-starting stream: " << stream.id
                              << " worker=" << worker << std::endl;
                    try {
                        std::string startError;
                        if (!streamManager.startStream(stream, &startError)) {
                            std::cerr << "Auto-start failed: stream=" << stream.id
                                      << " error="
                                      << (startError.empty() ? "unknown" : startError)
                                      << std::endl;
                        }
                    } catch (const std::exception& ex) {
                        // Resource exhaustion (for example pthread_create -> EAGAIN)
                        // must fail one stream, not terminate the complete headend.
                        std::cerr << "Auto-start exception contained: stream=" << stream.id
                                  << " error=" << ex.what() << std::endl;
                    } catch (...) {
                        std::cerr << "Auto-start unknown exception contained: stream="
                                  << stream.id << std::endl;
                    }
                }
            });
        }
    }

    // The control plane becomes responsive immediately. Auto-start workers and
    // standby prewarm continue independently in the background.
    std::cout << "DVBStreamer5 running on port " << configManager.config.httpPort << std::endl;
    std::cerr << "Calling ioc.run()" << std::endl;

    // A handler exception must not take down all 20+ active services.  Asio's
    // io_context remains usable after an exception escapes a handler, so keep
    // servicing the remaining descriptors and log the contained failure.
    while (!ioc.stopped()) {
        try {
            ioc.run();
        } catch (const std::exception& ex) {
            std::cerr << "io_context handler exception contained: " << ex.what() << std::endl;
        } catch (...) {
            std::cerr << "io_context unknown handler exception contained" << std::endl;
        }
    }

    if (standbyPrewarmWorker.joinable()) standbyPrewarmWorker.join();
    for (auto& worker : startupWorkers) {
        if (worker.joinable()) worker.join();
    }
    return 0;
}
