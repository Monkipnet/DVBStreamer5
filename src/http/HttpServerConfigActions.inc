#include "ExternalConfigTransfer.h"
#include "TileClipboardTransfer.h"
#include "AstraLegacy44.h"

// V588: server-side, single-tile copy. Never send full config or credentials.
std::string HttpServer::handleTileClipboardExport(
    const std::string& kind, const std::string& id) {
    using namespace dvbstreamer5::http::tile_clipboard;
    Json::Value result(Json::objectValue);
    result["result"] = "error";
    result["error"] = "Tile not found";
    if (!id.empty() && id.size() <= 256U && kind == "stream") {
        const auto it = std::find_if(configManager.config.streams.begin(),
            configManager.config.streams.end(),
            [&](const StreamConfig& stream) { return stream.id == id; });
        if (it != configManager.config.streams.end()) {
            result = envelope(kind, it->toJson());
            result["result"] = "ok";
        }
    } else if (!id.empty() && id.size() <= 128U && kind == "mpts") {
        const auto it = std::find_if(configManager.config.mptsOutputs.begin(),
            configManager.config.mptsOutputs.end(),
            [&](const MptsOutputConfig& output) { return output.id == id; });
        if (it != configManager.config.mptsOutputs.end()) {
            result = envelope(kind, it->toJson());
            result["result"] = "ok";
        }
    } else if (!id.empty() && id.size() <= 64U && kind == "wisi_epg") {
        const auto it = std::find_if(configManager.config.epgUdpOutputs.begin(),
            configManager.config.epgUdpOutputs.end(),
            [&](const EpgUdpOutputConfig& output) { return output.id == id; });
        if (it != configManager.config.epgUdpOutputs.end()) {
            result = envelope(kind, it->toJson());
            result["result"] = "ok";
        }
    }
    Json::StreamWriterBuilder writer;
    writer["indentation"] = "";
    return Json::writeString(writer, result);
}

// Paste never calls handleSaveConfig(): that generic path reconfigures *all*
// WISI UDP workers and may restart existing media on unrelated settings.
std::string HttpServer::handleTileClipboardPaste(const std::string& body) {
    using namespace dvbstreamer5::http::tile_clipboard;
    Json::Value reply(Json::objectValue);
    const auto finish = [&reply]() {
        Json::StreamWriterBuilder writer;
        writer["indentation"] = "";
        return Json::writeString(writer, reply);
    };
    const auto reject = [&reply, &finish](const std::string& reason) {
        reply["result"] = "error";
        reply["error"] = reason;
        return finish();
    };
    if (body.size() > 128U * 1024U)
        return reject("Clipboard transfer too large");
    Json::Value request;
    Json::CharReaderBuilder reader;
    std::string parseError;
    std::istringstream input(body);
    if (!Json::parseFromStream(reader, input, &request, &parseError) ||
        !request.isObject() || !request["item"].isObject() ||
        !isEnvelope(request["item"]))
        return reject("Invalid DVBStreamer5 tile clipboard format");
    const std::string action = request.get("action", "preview").asString();
    if (action != "preview" && action != "apply")
        return reject("Expected preview or apply");
    const bool preview = action == "preview";
    const auto& item = request["item"];
    const std::string kind = item["kind"].asString();
    Json::Value warnings(Json::arrayValue);
    Json::Value safe = kind == "stream"
        ? scrubStream(item["tile"], warnings)
        : kind == "mpts" ? scrubMpts(item["tile"], warnings)
                         : scrubWisi(item["tile"], warnings);
    if (!safe.isObject()) return reject("Invalid tile settings");
    reply["kind"] = kind;
    reply["preview"] = preview;
    reply["warnings"] = warnings;
    auto nextId = [&](const std::string& prefix, const auto& existing) {
        const auto stamp = std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        for (unsigned i = 0; i < 1024U; ++i) {
            const std::string candidate = prefix + std::to_string(stamp + i);
            if (std::none_of(existing.begin(), existing.end(), [&](const auto& cfg) {
                return cfg.id == candidate;
            })) return candidate;
        }
        return std::string{};
    };
    if (kind == "stream") {
        if (!safe["name"].isString() || !safe["input_uri"].isString() ||
            safe["name"].asString().empty() ||
            safe["name"].asString().size() > 128U ||
            safe["input_uri"].asString().size() > 4096U ||
            (safe.isMember("additional_outputs") &&
             (!safe["additional_outputs"].isArray() ||
              safe["additional_outputs"].size() > 16U)))
            return reject("Invalid stream name, input or outputs");
        StreamConfig stream = StreamConfig::fromJson(safe);
        stream.autoStart = false;
        stream.conditionalAccessClient.clear();
        stream.interfaceAddress.clear();
        stream.inputInterfaceAddress.clear();
        stream.inputInterfaceAddressConfigured = false;
        stream.xmltvSourceId.clear();
        stream.streamAuthMode = "inherit";
        const std::set<std::string> outputTypes = {
            "udp-cbr", "udp-vbr", "rtp", "http", "hls",
            "srt", "rtsp", "rtmp", "youtube"
        };
        const auto validOutput = [&](const std::string& type, int port) {
            if (!outputTypes.count(type)) return false;
            if (type == "http" || type == "hls" || type == "youtube") return true;
            return port > 0 && port <= 65535;
        };
        if ((!stream.testPattern && stream.inputUri.empty()) ||
            !validOutput(stream.outputType, stream.outputPort))
            return reject("Invalid stream input or output");
        for (auto& output : stream.additionalOutputs) {
            output.interfaceAddress.clear();
            output.srtPassphrase.clear();
            output.srtStreamId.clear();
            if (!validOutput(output.outputType, output.outputPort))
                return reject("Unsupported additional output or invalid port");
        }
        if (stream.inputUri.rfind("dvb://", 0) == 0 ||
            stream.inputUri.rfind("t2mi://", 0) == 0)
            warn(warnings, "DVB tuner mapping requires a manual review");
        if (stream.transcodeEnabled)
            warn(warnings, "Verify decoder/encoder availability on target");
        if (stream.epgEnabled && !stream.xmltvChannelId.empty())
            warn(warnings, "Verify XMLTV source/channel mapping on target");
        stream.id = nextId("stream-copy-", configManager.config.streams);
        if (stream.id.empty()) return reject("Unable to allocate stream ID");
        AppConfig candidate = configManager.config;
        candidate.streams.push_back(stream);
        std::string portError;
        if (!validateHttpPortsForConfig(candidate, portError))
            return reject("Target listener conflict: " + portError);
        reply["name"] = stream.name;
        reply["id"] = stream.id;
        reply["warnings"] = warnings;
        if (!preview) {
            const auto old = configManager.config.streams;
            configManager.config.streams.push_back(stream);
            if (!configManager.save()) {
                configManager.config.streams = old;
                return reject("Failed to save new stream tile");
            }
            streamManager.configureAutoStartRecovery();
            refreshHttpPorts();
        }
    } else if (kind == "mpts") {
        if (!safe["name"].isString() || safe["name"].asString().empty() ||
            safe["name"].asString().size() > 128U ||
            !safe["output_host"].isString() ||
            !safe["output_port"].isInt() ||
            !safe["services"].isArray() || safe["services"].size() > 120U)
            return reject("Invalid MPTS output settings");
        MptsOutputConfig output = MptsOutputConfig::fromJson(safe);
        if (output.services.empty())
            return reject("MPTS requires at least one source service");
        if (configManager.config.mptsOutputs.size() >= 64U)
            return reject("Maximum 64 MPTS outputs");
        in_addr address{};
        if (::inet_pton(AF_INET, output.outputHost.c_str(), &address) != 1 ||
            safe["output_port"].asInt() <= 0 ||
            safe["output_port"].asInt() > 65535)
            return reject("Invalid MPTS destination IP or port");
        output.id = nextId("mpts-copy-", configManager.config.mptsOutputs);
        if (output.id.empty()) return reject("Unable to allocate MPTS output ID");
        output.autoStart = false;
        output.interfaceAddress.clear();
        // Keep the original stream ID mapping in a stopped output. IDs may be
        // absent on target; the operator can rebind channels in MPTS editor.
        std::set<std::string> targetIds;
        for (const auto& s : configManager.config.streams)
            targetIds.insert(s.id);
        unsigned missing = 0;
        for (const auto& s : output.services)
            if (!targetIds.count(s.streamId)) ++missing;
        if (missing)
            warn(warnings, std::to_string(missing) +
                " MPTS services have no matching stream ID on this server; reassign before start");
        if (output.services.empty())
            warn(warnings, "MPTS has no services; assign channels before start");
        reply["name"] = output.name;
        reply["id"] = output.id;
        reply["channel_count"] = Json::UInt(output.services.size());
        reply["warnings"] = warnings;
        if (!preview) {
            const auto previous = configManager.config.mptsOutputs;
            configManager.config.mptsOutputs.push_back(output);
            if (!configManager.save()) {
                configManager.config.mptsOutputs = previous;
                return reject("Failed to save new MPTS output");
            }
            // Existing MPTS outputs with unchanged configuration retain their
            // running state; the newly imported output never auto-starts.
            streamManager.configureMptsOutputs();
        }
    } else {
        if (!safe["name"].isString() ||
            safe["name"].asString().size() > 128U ||
            !safe["output_host"].isString() ||
            !safe["services"].isArray() || safe["services"].size() > 64U)
            return reject("Invalid WISI EPG output settings");
        if (configManager.config.epgUdpOutputs.size() >= 8U)
            return reject("Maximum 8 WISI EPG outputs");
        EpgUdpOutputConfig output = EpgUdpOutputConfig::fromJson(safe);
        if (!EpgUdpOutputManager::validDestination(output.outputHost) ||
            output.outputPort <= 0 || output.outputPort > 65535)
            return reject("Invalid WISI EPG multicast endpoint");
        output.enabled = false;
        output.autoStart = false;
        output.interfaceAddress.clear();
        for (const auto& service : output.services) {
            if (!service.streamId.empty() &&
                std::none_of(configManager.config.streams.begin(),
                    configManager.config.streams.end(),
                    [&](const StreamConfig& stream) {
                        return stream.id == service.streamId;
                    })) warn(warnings, "WISI EPG channel references an unavailable stream; reassign it");
            if (!service.xmltvSourceId.empty() &&
                std::none_of(configManager.config.xmltvSources.begin(),
                    configManager.config.xmltvSources.end(),
                    [&](const XmltvSourceConfig& xmltv) {
                        return xmltv.id == service.xmltvSourceId;
                    })) warn(warnings, "WISI EPG references an unavailable XMLTV source; reassign it");
        }
        output.id = nextId("wisi-epg-copy-", configManager.config.epgUdpOutputs);
        if (output.id.empty()) return reject("Unable to allocate WISI EPG output ID");
        reply["name"] = output.name;
        reply["id"] = output.id;
        reply["channel_count"] = Json::UInt(output.services.size());
        reply["warnings"] = warnings;
        if (!preview) {
            const auto old = configManager.config.epgUdpOutputs;
            configManager.config.epgUdpOutputs.push_back(output);
            if (!configManager.save()) {
                configManager.config.epgUdpOutputs = old;
                return reject("Failed to save new WISI EPG tile");
            }
            // A stopped output does not need to restart any running UDP worker.
            streamManager.configureExternalXmltvSources();
        }
    }
    reply["result"] = "ok";
    reply["applied"] = !preview;
    return finish();
}

std::string HttpServer::handleConfigExport(const std::string& body) {
    // Empty body preserves legacy full DVBStreamer5 backup semantics.
    if (!body.empty()) {
        if (body.size() > 8192) return R"({"result":"error","error":"oversized export request"})";
        Json::Value request;
        Json::CharReaderBuilder reader;
        std::string error;
        std::istringstream input(body);
        if (!Json::parseFromStream(reader,input,&request,&error) ||
            !request.isObject() || !request["format"].isString())
            return R"({"result":"error","error":"invalid export request"})";
        const std::string format = request["format"].asString();
        if (format != "astra" && format != "astra44" && format != "flussonic")
            return R"({"result":"error","error":"unsupported export format"})";
        std::vector<std::string> warnings;
        Json::Value reply(Json::objectValue);
        reply["result"] = "ok";
        reply["format"] = format;
        Json::StreamWriterBuilder writer;
        writer["indentation"] = "  ";
        if (format == "astra") {
            reply["content"] = Json::writeString(writer,
                dvbstreamer5::external_config::exportAstra(
                    configManager.config.streams,warnings));
            reply["filename"] = "dvbstreamer5-to-astra.json";
        } else if (format == "astra44") {
            reply["content"] = dvbstreamer5::external_config::astra44::exportLegacy(
                configManager.config.streams,warnings);
            reply["filename"] = "dvbstreamer5-to-astra-4.4.18x.conf";
        } else {
            reply["content"] = dvbstreamer5::external_config::exportFlussonic(
                configManager.config.streams,warnings);
            reply["filename"] = "dvbstreamer5-to-flussonic.conf";
        }
        Json::Value warningList(Json::arrayValue);
        for(const auto& warning:warnings)
            if(warningList.size()<30) warningList.append(warning);
        reply["warnings"] = warningList;
        reply["warning_count"] = Json::UInt64(warnings.size());
        reply["partial"] = !warnings.empty();
        writer["indentation"] = "";
        return Json::writeString(writer,reply);
    }
    Json::Value backup;
    backup["format"] = "dvbstreamer5-config-backup";
    backup["format_version"] = 1;
    backup["program_version"] = kProgramVersion;
    backup["contains_sensitive_data"] = true;
    backup["config"] = configManager.config.toJson();
    backup["subscribers"] = configManager.subscribers.toJson();
    Json::StreamWriterBuilder writer;
    writer["indentation"] = "  ";
    return Json::writeString(writer, backup);
}

std::string HttpServer::handleConfigImport(const std::string& body) {
    auto jsonReply = [](const Json::Value& value) {
        Json::StreamWriterBuilder writer;
        writer["indentation"] = "";
        return Json::writeString(writer, value);
    };
    auto errorReply = [&](const std::string& message) {
        Json::Value response;
        response["result"] = "error";
        response["error"] = message;
        return jsonReply(response);
    };
    auto parseJsonText = [](const std::string& text, Json::Value& root, std::string& error) {
        Json::CharReaderBuilder builder;
        std::istringstream input(text);
        return Json::parseFromStream(builder, input, &root, &error);
    };
    auto canonicalOutputType = [](std::string type, bool cbr) {
        type = toLower(type);
        if (type == "udp_cbr" || type == "udpcbr") type = "udp-cbr";
        if (type == "udp_vbr" || type == "udpvbr") type = "udp-vbr";
        if (type == "udp") type = cbr ? "udp-cbr" : "udp-vbr";
        return type;
    };
    auto supportedOutputType = [](const std::string& type) {
        static const std::set<std::string> supported = {
            "udp-cbr", "udp-vbr", "rtp", "http", "hls", "srt",
            "rtsp", "rtmp", "youtube"
        };
        return supported.find(type) != supported.end();
    };
    auto portRequired = [](const std::string& type) {
        return type == "udp-cbr" || type == "udp-vbr" || type == "rtp" ||
               type == "srt" || type == "rtsp" || type == "rtmp";
    };

    Json::Value request;
    std::string parseError;
    if (!parseJsonText(body, request, parseError) || !request.isObject()) {
        return errorReply("invalid import request: " + parseError);
    }
    const std::string action = toLower(request.get("action", "preview").asString());
    if (action != "preview" && action != "apply") {
        return errorReply("unsupported import action");
    }
    const std::string sourceKind = toLower(request.get("source_kind", "auto").asString());
    const std::string filename = request.get("filename", "").asString();
    const std::string content = request.get("content", "").asString();
    if (content.empty()) return errorReply("configuration file is empty");
    if (content.size() > 4U * 1024U * 1024U)
        return errorReply("configuration file exceeds 4 MiB");

    if (sourceKind == "astra" || sourceKind == "astra44" || sourceKind == "flussonic") {
        dvbstreamer5::external_config::Conversion imported;
        std::string conversionError;
        const bool valid = sourceKind == "astra"
            ? dvbstreamer5::external_config::parseAstra(
                content, imported, conversionError)
            : sourceKind == "astra44"
            ? dvbstreamer5::external_config::astra44::importLegacy(
                content, imported, conversionError)
            : dvbstreamer5::external_config::parseFlussonic(
                content, imported, conversionError);
        if (!valid) return errorReply(conversionError);
        if (imported.streams.size() > 512)
            return errorReply("more than 512 streams: split into smaller imports");

        // Append to a copy; never replace live streams, subscribers, CAM,
        // panel login/port or server-wide settings from foreign files.
        AppConfig candidate = configManager.config;
        std::size_t duplicates = 0;
        const std::size_t added = dvbstreamer5::external_config::mergeNewOnly(
            imported, candidate.streams, sourceKind, duplicates);
        Json::Value response(Json::objectValue);
        response["result"] = "ok";
        response["source"] = sourceKind == "astra" ? "Cesbo Astra JSON" :
                             sourceKind == "astra44" ? "Cesbo Astra 4.4.18x Lua" : "Flussonic";
        response["preview"] = action == "preview";
        response["streams"] = Json::UInt64(imported.streams.size());
        response["new_streams"] = Json::UInt64(added);
        response["duplicates"] = Json::UInt64(duplicates);
        response["ignored"] = Json::UInt64(imported.ignored);
        std::size_t outputCount = 0;
        for (const auto& stream : imported.streams)
            outputCount += 1 + stream.additionalOutputs.size();
        response["outputs"] = Json::UInt64(outputCount);
        response["cam_clients"] = Json::UInt64(0);
        response["mpts_outputs"] = Json::UInt64(0);
        response["subscribers_present"] = false;
        response["access_preserved"] = true;
        response["target_http_port"] = candidate.httpPort;
        Json::Value warnings(Json::arrayValue);
        for (const auto& warning : imported.warnings)
            if (warnings.size() < 30) warnings.append(warning);
        response["warnings"] = warnings;
        response["warning_count"] = Json::UInt64(imported.warnings.size());
        if (action == "preview") return jsonReply(response);
        if (!added) return errorReply("No new streams to import");
        // Imported streams are auto_start=false; unchanged running streams
        // are compared by the normal config-save path and left alone.
        Json::StreamWriterBuilder writer;
        writer["indentation"] = "";
        const std::string saveResult = handleSaveConfig(
            Json::writeString(writer, candidate.toJson()));
        Json::Value saveReply;
        std::string saveError;
        if (!parseJsonText(saveResult, saveReply, saveError) ||
            saveReply.get("result", "error").asString() != "ok")
            return errorReply(saveReply.get("error",
                "failed to save migrated streams").asString());
        response["preview"] = false;
        response["applied"] = true;
        return jsonReply(response);
    }

    Json::Value importedRoot;
    parseError.clear();
    if (!parseJsonText(content, importedRoot, parseError) || !importedRoot.isObject()) {
        return errorReply("invalid configuration JSON: " + parseError);
    }

    const bool backupBundle =
        importedRoot.get("format", "").asString() == "dvbstreamer5-config-backup";
    Json::Value configRoot = backupBundle ? importedRoot["config"] : importedRoot;
    if (!configRoot.isObject()) return errorReply("backup does not contain a valid config object");
    if (!configRoot.isMember("streams") || !configRoot["streams"].isArray()) {
        return errorReply("configuration does not contain a streams array");
    }

    std::string lowerFilename = toLower(filename);
    const bool legacyFilename =
        lowerFilename == "tvstreammersat5-config.json" ||
        lowerFilename == "tvstreammer5-config.json" ||
        lowerFilename == "tvstreamer5-config.json";
    const bool legacyImport = sourceKind == "tvstreammer5" || sourceKind == "tvstreamer5" ||
                              (sourceKind == "auto" && legacyFilename);

    // A raw config copied from disk can contain an AES-GCM password bound to a
    // different local key. Preserve current access for every raw/legacy import.
    // Only our explicit backup bundle contains a portable runtime password and
    // is allowed to restore login/password/http_port.
    const bool preserveAccess = legacyImport || !backupBundle;
    if (preserveAccess) {
        configRoot["login"] = configManager.config.login;
        configRoot["password"] = configManager.config.password;
        configRoot["http_port"] = configManager.config.httpPort;
    }

    // Config import must never resurrect a previously rotated/revoked API
    // key from an older backup, even when restoring a full admin bundle.
    configRoot["trust_local_proxy_real_ip"] =
        configManager.config.trustLocalProxyRealIp;
    configRoot["stream_auth_api_key_sha256"] =
        configManager.config.streamAuthApiKeySha256;
    configRoot["stream_auth_api_allowed_ips"] =
        configManager.config.streamAuthApiAllowedIps;
    AppConfig candidate = AppConfig::fromJson(configRoot);
    std::set<std::string> streamIds;
    std::size_t outputCount = 0;
    for (std::size_t index = 0; index < candidate.streams.size(); ++index) {
        const auto& stream = candidate.streams[index];
        if (stream.id.empty()) {
            return errorReply("stream #" + std::to_string(index + 1) + " has an empty id");
        }
        if (!streamIds.insert(stream.id).second) {
            return errorReply("duplicate stream id: " + stream.id);
        }
        if (!stream.testPattern && stream.inputUri.empty()) {
            return errorReply("stream " + stream.id + " has an empty input_uri");
        }
        const std::string primaryType = canonicalOutputType(stream.outputType, stream.cbr);
        if (!supportedOutputType(primaryType)) {
            return errorReply("stream " + stream.id + " has unsupported output type: " + stream.outputType);
        }
        if (portRequired(primaryType) && (stream.outputPort <= 0 || stream.outputPort > 65535)) {
            return errorReply("stream " + stream.id + " has invalid primary output port");
        }
        ++outputCount;
        for (std::size_t outIndex = 0; outIndex < stream.additionalOutputs.size(); ++outIndex) {
            const auto& output = stream.additionalOutputs[outIndex];
            const std::string type = canonicalOutputType(output.outputType, false);
            if (!supportedOutputType(type)) {
                return errorReply("stream " + stream.id + " has unsupported additional output type: " + output.outputType);
            }
            if (portRequired(type) && (output.outputPort <= 0 || output.outputPort > 65535)) {
                return errorReply("stream " + stream.id + " has invalid additional output port");
            }
            ++outputCount;
        }
    }

    std::set<std::string> camIds;
    for (const auto& client : candidate.camClients) {
        if (client.id.empty()) return errorReply("CAM client with empty id");
        if (!camIds.insert(client.id).second) return errorReply("duplicate CAM client id: " + client.id);
    }

    Json::Value subscribersRoot;
    bool hasSubscribers = false;
    if (backupBundle && importedRoot.isMember("subscribers")) {
        subscribersRoot = importedRoot["subscribers"];
        hasSubscribers = subscribersRoot.isObject();
        if (!hasSubscribers) return errorReply("backup subscribers section is invalid");
    }
    const std::string subscribersContent = request.get("subscribers_content", "").asString();
    if (!subscribersContent.empty()) {
        parseError.clear();
        if (!parseJsonText(subscribersContent, subscribersRoot, parseError) || !subscribersRoot.isObject()) {
            return errorReply("invalid subscribers JSON: " + parseError);
        }
        hasSubscribers = true;
    }

    SubscriberListConfig candidateSubscribers;
    if (hasSubscribers) candidateSubscribers = SubscriberListConfig::fromJson(subscribersRoot);

    Json::Value response;
    response["result"] = "ok";
    response["preview"] = action == "preview";
    response["source"] = legacyImport ? "TVStreammer5" : (backupBundle ? "DVBStreamer5 backup" : "DVBStreamer5 raw config");
    response["streams"] = Json::UInt64(candidate.streams.size());
    response["outputs"] = Json::UInt64(outputCount);
    response["cam_clients"] = Json::UInt64(candidate.camClients.size());
    response["mpts_outputs"] = Json::UInt64(candidate.mptsOutputs.size());
    response["subscribers"] = Json::UInt64(hasSubscribers ? candidateSubscribers.subscribers.size() : 0);
    response["subscribers_present"] = hasSubscribers;
    response["access_preserved"] = preserveAccess;
    response["target_http_port"] = candidate.httpPort;
    response["format_version"] = backupBundle ? importedRoot.get("format_version", 0).asInt() : 0;

    if (action == "preview") return jsonReply(response);

    const SubscriberListConfig previousSubscribers = configManager.subscribers;
    const bool filteringChanged = hasSubscribers &&
        previousSubscribers.filteringEnabled != candidateSubscribers.filteringEnabled;
    bool subscriberFileChanged = false;
    if (hasSubscribers) {
        configManager.subscribers = candidateSubscribers;
        if (!configManager.saveSubscribers()) {
            configManager.subscribers = previousSubscribers;
            return errorReply("failed to save imported subscribers");
        }
        subscriberFileChanged = true;
    }

    Json::StreamWriterBuilder writer;
    writer["indentation"] = "";
    const std::string configPayload = Json::writeString(writer, configRoot);
    const std::string saveResult = handleSaveConfig(configPayload);
    Json::Value saveReply;
    parseError.clear();
    const bool parsedSaveReply = parseJsonText(saveResult, saveReply, parseError);
    if ((parsedSaveReply && saveReply.get("result", "").asString() == "error") ||
        (!parsedSaveReply && saveResult.find("error") != std::string::npos)) {
        if (subscriberFileChanged) {
            configManager.subscribers = previousSubscribers;
            (void)configManager.saveSubscribers();
        }
        return saveResult;
    }

    if (hasSubscribers) {
        (void)streamManager.enforceSubscriberAccess();
        if (filteringChanged) (void)streamManager.restartAllSrtOutputs();
    }

    response["preview"] = false;
    response["applied"] = true;
    response["target_http_port"] = configManager.config.httpPort;
    return jsonReply(response);
}

std::string HttpServer::handleSaveConfig(const std::string& body) {
    Json::CharReaderBuilder readerBuilder;
    Json::Value root;
    std::string errs;
    std::istringstream ss(body);
    if (!Json::parseFromStream(readerBuilder, ss, &root, &errs)) {
        const std::string message = "Invalid config payload: " + errs;
        std::cerr << message << std::endl;
        Json::Value response; response["result"] = "error"; response["error"] = message;
        Json::StreamWriterBuilder writer; return Json::writeString(writer, response);
    }
    // Dedicated metadata-only save: never stop/recreate stream pipelines just
    // because the operator changed the global restart clock.
    if (root.isObject() && root.size() == 1 && root.isMember("restart_schedule")) {
        const auto previous = configManager.config.restartSchedule;
        configManager.config.restartSchedule = StreamRestartSchedule::fromJson(root["restart_schedule"]);
        Json::Value response(Json::objectValue);
        if (!configManager.save()) {
            configManager.config.restartSchedule = previous;
            response["result"] = "error";
            response["error"] = "failed to save global restart schedule";
        } else {
            streamManager.configureRestartSchedule();
            response["result"] = "ok";
            response["restart_schedule"] = configManager.config.restartSchedule.toJson();
        }
        Json::StreamWriterBuilder writer;
        return Json::writeString(writer, response);
    }
    const AppConfig previousConfig = configManager.config;
    const auto previousStreams = streamConfigById(previousConfig.streams);
    const auto managedSnapshot = streamManager.snapshot();
    AppConfig nextConfig = AppConfig::fromJson(root);
    // Only the dedicated admin checkbox API may change trust in proxy headers.
    nextConfig.trustLocalProxyRealIp=previousConfig.trustLocalProxyRealIp;
    if (!root.isMember("login") || root.get("login", "").asString().empty()) {
        nextConfig.login = configManager.config.login;
    }
    if (!root.isMember("password") || root.get("password", "").asString().empty()) {
        nextConfig.password = configManager.config.password;
    }
    if (!root.isMember("server_name") || root.get("server_name", "").asString().empty()) {
        nextConfig.serverName = configManager.config.serverName;
    }
    if (!root.isMember("http_port") || nextConfig.httpPort <= 0 || nextConfig.httpPort > 65535) {
        nextConfig.httpPort = configManager.config.httpPort;
    }
    if (!root.isMember("language")) {
        nextConfig.language = configManager.config.language;
    }
    // Ordinary tile and UI saves omit backend-auth fields. Never silently
    // disable token authorization or erase the middleware URL.
    if (!root.isMember("stream_auth_backend_enabled"))
        nextConfig.streamAuthBackendEnabled = previousConfig.streamAuthBackendEnabled;
    if (!root.isMember("stream_auth_backend_url"))
        nextConfig.streamAuthBackendUrl = previousConfig.streamAuthBackendUrl;
    if (!root.isMember("stream_auth_backend_timeout_ms"))
        nextConfig.streamAuthBackendTimeoutMs = previousConfig.streamAuthBackendTimeoutMs;
    if (!root.isMember("stream_auth_recheck_minutes"))
        nextConfig.streamAuthRecheckMinutes = previousConfig.streamAuthRecheckMinutes;
    if (!root.isMember("stream_auth_end_url"))
        nextConfig.streamAuthEndUrl = previousConfig.streamAuthEndUrl;
    // Only the dedicated key-rotation endpoint can replace credentials.
    nextConfig.streamAuthApiKeySha256 = previousConfig.streamAuthApiKeySha256;
    nextConfig.streamAuthApiAllowedIps = previousConfig.streamAuthApiAllowedIps;
    // Partial settings and channel-editor saves must never clear Telegram
    // credentials. Explicit non-empty updates still take effect immediately.
    const auto preserveTelegramField = [&](const char* key, std::string& value,
                                            const std::string& current) {
        if (!root.isMember(key) || !root[key].isString() ||
            root[key].asString().empty()) {
            value = current;
        }
    };
    preserveTelegramField("telegram_token", nextConfig.telegramToken,
                          previousConfig.telegramToken);
    preserveTelegramField("telegram_chat_id", nextConfig.telegramChatId,
                          previousConfig.telegramChatId);
    if (!root.isMember("restart_schedule")) {
        nextConfig.restartSchedule = previousConfig.restartSchedule;
    }
    if (!root.isMember("ticker_overlays")) {
        nextConfig.tickerOverlays = previousConfig.tickerOverlays;
    }
    if (!root.isMember("srt_vps_vds_optimization")) {
        nextConfig.srtVpsVdsOptimization = configManager.config.srtVpsVdsOptimization;
    }
    // The network-monitor modal is the owner of this setting. Saving a tile,
    // language, or global settings does not send this array; an omitted or
    // malformed field must NEVER turn off active UDP/RTP interface filters.
    // An explicitly supplied [] is still an intentional full-config disable.
    if (!root.isMember("udp_input_filter_interfaces") ||
        !root["udp_input_filter_interfaces"].isArray()) {
        nextConfig.udpInputFilterInterfaces = previousConfig.udpInputFilterInterfaces;
    }
    if (!root.isMember("cam_clients")) {
        nextConfig.camClients = configManager.config.camClients;
    }
    if (!root.isMember("mpts_outputs")) {
        nextConfig.mptsOutputs = configManager.config.mptsOutputs;
    }
    if (!root.isMember("xmltv_sources")) {
        nextConfig.xmltvSources = configManager.config.xmltvSources;
    }
    if (!root.isMember("epg_udp_outputs") ||
        !root["epg_udp_outputs"].isArray()) {
        nextConfig.epgUdpOutputs = configManager.config.epgUdpOutputs;
    }
    const bool hasStreamArray = root.isMember("streams") && root["streams"].isArray();
    const bool explicitlyAllowEmptyStreams = root.get("allow_empty_streams", false).asBool();
    if ((!hasStreamArray || nextConfig.streams.empty()) &&
        !previousConfig.streams.empty() && !explicitlyAllowEmptyStreams) {
        nextConfig.streams = previousConfig.streams;
        std::cerr << "Config save preserved " << previousConfig.streams.size()
                  << " existing stream(s): request contained no streams or an empty stream list"
                  << std::endl;
    }
    {
        std::set<std::string> validStreamIds;
        for (const auto& stream : nextConfig.streams) validStreamIds.insert(stream.id);
        for (auto& output : nextConfig.mptsOutputs) {
            output.services.erase(std::remove_if(output.services.begin(), output.services.end(),
                [&](const MptsServiceConfig& service) {
                    return !validStreamIds.count(service.streamId);
                }), output.services.end());
        }
        nextConfig.mptsOutputs.erase(std::remove_if(nextConfig.mptsOutputs.begin(), nextConfig.mptsOutputs.end(),
            [](const MptsOutputConfig& output) { return output.services.empty(); }),
            nextConfig.mptsOutputs.end());
    }
    // 203.67: the VPS/VDS SRT profile is a server-wide switch. Propagate the
    // runtime flag into every stream before comparison so active SRT pipelines
    // are hard-restarted and recreate their sockets when the switch changes.
    for (auto& stream : nextConfig.streams) {
        stream.srtVpsVdsOptimization = nextConfig.srtVpsVdsOptimization;
    }
    for (const auto& stream : nextConfig.streams) {
        if (stream.activationMode == "ondemand" &&
            !hasOutputType(stream, "http") && !hasOutputType(stream, "hls")) {
            Json::Value response; response["result"] = "error";
            response["error"] = "OnDemand stream requires at least one HTTP or HLS output: " + stream.id;
            Json::StreamWriterBuilder writer; return Json::writeString(writer, response);
        }
    }

    std::string listenerError;
    if (!validateHttpPortsForConfig(nextConfig, listenerError)) {
        std::cerr << "Config save rejected: " << listenerError << std::endl;
        Json::Value response; response["result"] = "error"; response["error"] = listenerError;
        Json::StreamWriterBuilder writer; return Json::writeString(writer, response);
    }
    const auto nextStreams = streamConfigById(nextConfig.streams);
    std::vector<std::string> streamsToStop;
    std::vector<StreamConfig> streamsToRestart;
    for (const auto& [id, state] : managedSnapshot) {
        (void)state;
        const auto next = nextStreams.find(id);
        if (next == nextStreams.end()) {
            streamsToStop.push_back(id);
            continue;
        }
        const auto previous = previousStreams.find(id);
        if (previous == previousStreams.end() || !sameStreamConfig(previous->second, next->second)) {
            if (next->second.activationMode == "ondemand") streamsToStop.push_back(id);
            else streamsToRestart.push_back(next->second);
        }
    }

    bool camClientsChanged = previousConfig.camClients.size() != nextConfig.camClients.size();
    if (!camClientsChanged) {
        for (std::size_t index = 0; index < previousConfig.camClients.size(); ++index) {
            if (previousConfig.camClients[index].toJson() != nextConfig.camClients[index].toJson()) {
                camClientsChanged = true;
                break;
            }
        }
    }

    configManager.config = nextConfig;
    streamManager.configureAutoStartRecovery();
    configManager.save();
    dvbstreamer5::media::ticker::TickerOverlay::instance().configure(configManager.config.tickerOverlays);
    // A changed XMLTV URL or daily schedule is metadata-only. It must not
    // retune a DVB card, reconfigure CA or interrupt transcoding.
    streamManager.configureExternalXmltvSources();
    streamManager.configureEpgUdpOutputs();
    streamManager.configureRestartSchedule();
    // V10.8.100: CardManager::configure() synchronizes OSCam-mini and may
    // restart its systemd service when listener configuration changes. A
    // stream-only/partial config save must not restart OSCam or reload the CA
    // plugin when the CAM client configuration is byte-for-byte unchanged.
    if (camClientsChanged) {
        CardManager::instance().configure(configManager.config.camClients);
    }
    refreshHttpPorts();

    for (const auto& id : streamsToStop) {
        std::cerr << "Stopping stream after config save: " << id << std::endl;
        streamManager.stopStream(id);
    }
    for (const auto& stream : streamsToRestart) {
        std::cerr << "Hard restarting stream after config change: " << stream.id << std::endl;
        if (!streamManager.restartStream(stream)) {
            std::cerr << "Hard restart failed for stream: " << stream.id << std::endl;
        }
    }
    streamManager.configureMptsOutputs();
    Json::Value response; response["result"] = "ok";
    Json::StreamWriterBuilder writer; return Json::writeString(writer, response);
}

std::string HttpServer::handleMptsSave(const std::string& body) {
    Json::Value response;
    Json::Value request;
    Json::CharReaderBuilder readerBuilder;
    std::string errors;
    std::istringstream input(body);
    if (!Json::parseFromStream(readerBuilder, input, &request, &errors) ||
        !request.isMember("outputs") || !request["outputs"].isArray()) {
        response["result"] = "error";
        response["error"] = errors.empty() ? "MPTS request must contain outputs[]" : errors;
        Json::StreamWriterBuilder writer;
        return Json::writeString(writer, response);
    }

    std::set<std::string> availableStreams;
    for (const auto& stream : configManager.config.streams) availableStreams.insert(stream.id);
    std::set<std::string> ids;
    std::vector<MptsOutputConfig> outputs;
    for (const auto& item : request["outputs"]) {
        auto output = MptsOutputConfig::fromJson(item);
        if (output.id.empty() || cleanPathToken(output.id) != output.id) {
            response["result"] = "error";
            response["error"] = "MPTS output id must contain only letters, digits, '-' or '_'";
            Json::StreamWriterBuilder writer;
            return Json::writeString(writer, response);
        }
        if (!ids.insert(output.id).second) {
            response["result"] = "error";
            response["error"] = "Duplicate MPTS output id: " + output.id;
            Json::StreamWriterBuilder writer;
            return Json::writeString(writer, response);
        }
        if (output.services.empty()) {
            response["result"] = "error";
            response["error"] = "MPTS output has no services: " + output.id;
            Json::StreamWriterBuilder writer;
            return Json::writeString(writer, response);
        }
        for (const auto& service : output.services) {
            if (!availableStreams.count(service.streamId)) {
                response["result"] = "error";
                response["error"] = "MPTS references unknown stream: " + service.streamId;
                Json::StreamWriterBuilder writer;
                return Json::writeString(writer, response);
            }
        }
        in_addr address{};
        if (::inet_pton(AF_INET, output.outputHost.c_str(), &address) != 1) {
            response["result"] = "error";
            response["error"] = "Invalid MPTS IPv4 output address: " + output.outputHost;
            Json::StreamWriterBuilder writer;
            return Json::writeString(writer, response);
        }
        outputs.push_back(std::move(output));
    }

    const auto previous = configManager.config.mptsOutputs;
    configManager.config.mptsOutputs = std::move(outputs);
    if (!configManager.save()) {
        configManager.config.mptsOutputs = previous;
        response["result"] = "error";
        response["error"] = "Failed to save MPTS configuration";
    } else {
        streamManager.configureMptsOutputs();
        response = streamManager.mptsSnapshot();
        response["result"] = "ok";
    }
    Json::StreamWriterBuilder writer;
    return Json::writeString(writer, response);
}

std::string HttpServer::handleMptsAction(const std::string& body) {
    Json::Value response;
    Json::Value request;
    Json::CharReaderBuilder readerBuilder;
    std::string errors;
    std::istringstream input(body);
    if (!Json::parseFromStream(readerBuilder, input, &request, &errors)) {
        response["result"] = "error";
        response["error"] = "Invalid MPTS action: " + errors;
    } else {
        const std::string id = request.get("id", "").asString();
        const std::string action = toLower(request.get("action", "").asString());
        std::string error;
        bool ok = false;
        // Clipboard-imported MPTS may refer to channel IDs on another
        // server. Do not start an incomplete transport until remapped.
        const auto cfg = std::find_if(configManager.config.mptsOutputs.begin(),
            configManager.config.mptsOutputs.end(),
            [&](const MptsOutputConfig& output) { return output.id == id; });
        bool missingStreams = false;
        if ((action == "start" || action == "restart") &&
            cfg != configManager.config.mptsOutputs.end()) {
            for (const auto& service : cfg->services)
                if (std::none_of(configManager.config.streams.begin(),
                    configManager.config.streams.end(),
                    [&](const StreamConfig& s) { return s.id == service.streamId; })) {
                    missingStreams = true;
                    break;
                }
        }
        if (missingStreams) {
            error = "MPTS contains channels from another server; reassign in editor";
        } else if (action == "start") {
            ok = streamManager.startMptsOutput(id, &error);
        } else if (action == "stop") {
            ok = streamManager.stopMptsOutput(id);
            if (!ok) error = "MPTS output not found: " + id;
        } else if (action == "restart") {
            streamManager.stopMptsOutput(id);
            ok = streamManager.startMptsOutput(id, &error);
        } else {
            error = "Unknown MPTS action: " + action;
        }
        response = streamManager.mptsSnapshot();
        response["result"] = ok ? "ok" : "error";
        if (!ok) response["error"] = error;
    }
    Json::StreamWriterBuilder writer;
    return Json::writeString(writer, response);
}

std::string HttpServer::listBackupFiles() {
    Json::Value root;
    Json::Value files(Json::arrayValue);
    const auto directory = std::filesystem::current_path() / "backup-files";
    std::error_code ec;
    std::filesystem::create_directories(directory, ec);
    if (ec) {
        root["error"] = "failed to create backup-files directory";
    } else {
        struct BackupFileEntry {
            std::filesystem::path path;
            std::filesystem::file_time_type modified;
            uintmax_t size = 0;
        };
        std::vector<BackupFileEntry> entries;
        for (const auto& entry : std::filesystem::directory_iterator(directory, ec)) {
            if (ec) break;
            if (!entry.is_regular_file(ec) || ec) {
                ec.clear();
                continue;
            }
            BackupFileEntry item;
            item.path = entry.path();
            item.modified = entry.last_write_time(ec);
            if (ec) {
                ec.clear();
                item.modified = std::filesystem::file_time_type::min();
            }
            item.size = entry.file_size(ec);
            if (ec) {
                ec.clear();
                item.size = 0;
            }
            entries.push_back(std::move(item));
        }
        std::sort(entries.begin(), entries.end(), [](const BackupFileEntry& left, const BackupFileEntry& right) {
            return left.modified > right.modified;
        });
        for (const auto& entry : entries) {
            Json::Value item;
            item["name"] = entry.path.filename().string();
            item["path"] = entry.path.string();
            item["size"] = Json::UInt64(entry.size);
            files.append(item);
        }
    }
    root["files"] = files;
    Json::StreamWriterBuilder writer;
    return Json::writeString(writer, root);
}

std::string HttpServer::handleUploadBackupFile(const std::string& target, const std::string& body) {
    Json::Value root;
    if (body.empty()) {
        root["error"] = "empty file";
    } else {
        const std::string streamId = cleanPathToken(urlDecode(queryValue(target, "stream_id")));
        const std::string requestedName = cleanFileName(urlDecode(queryValue(target, "filename")));
        const std::string prefix = streamId.empty() ? "stream" : streamId;
        const auto directory = std::filesystem::current_path() / "backup-files";
        std::error_code ec;
        std::filesystem::create_directories(directory, ec);
        if (ec) {
            root["error"] = "failed to create backup-files directory";
        } else {
            const auto destination = directory /
                (prefix + "-" + std::to_string(unixNowSeconds()) + "-" + requestedName);
            std::ofstream output(destination, std::ios::binary);
            if (!output.is_open()) {
                root["error"] = "failed to open destination file";
            } else {
                output.write(body.data(), static_cast<std::streamsize>(body.size()));
                output.close();
                root["path"] = destination.string();
                root["filename"] = requestedName;
                root["size"] = Json::UInt64(body.size());
            }
        }
    }

    Json::StreamWriterBuilder writer;
    return Json::writeString(writer, root);
}

std::string HttpServer::handleDeleteBackupFile(const std::string& body) {
    Json::Value response;
    Json::CharReaderBuilder readerBuilder;
    Json::Value request;
    std::string errors;
    std::istringstream input(body);
    if (!Json::parseFromStream(readerBuilder, input, &request, &errors)) {
        response["error"] = "invalid request";
    } else {
        const std::string requestedName = request.get("name", "").asString();
        const std::string safeName = cleanFileName(requestedName);
        if (requestedName.empty() || safeName != requestedName) {
            response["error"] = "invalid filename";
        } else {
            const auto directory = std::filesystem::current_path() / "backup-files";
            const auto filePath = directory / safeName;
            std::error_code ec;
            if (!std::filesystem::exists(filePath, ec) || ec || !std::filesystem::is_regular_file(filePath, ec)) {
                response["error"] = "file not found";
            } else if (!std::filesystem::remove(filePath, ec) || ec) {
                response["error"] = "failed to delete file";
            } else {
                response["result"] = "ok";
                response["name"] = safeName;
                response["path"] = filePath.string();
            }
        }
    }
    Json::StreamWriterBuilder writer;
    return Json::writeString(writer, response);
}

std::string HttpServer::handleStartStream(const std::string& body) {
    Json::Value response;
    Json::CharReaderBuilder readerBuilder;
    Json::Value root;
    std::string errs;
    std::istringstream ss(body);
    if (!Json::parseFromStream(readerBuilder, ss, &root, &errs)) {
        const std::string message = "Invalid start-stream payload: " + errs;
        std::cerr << message << std::endl;
        response["result"] = "error";
        response["error"] = message;
        Json::StreamWriterBuilder writer;
        return Json::writeString(writer, response);
    }

    const std::string streamId = root.get("id", "").asString();
    const auto configuredStream = std::find_if(
        configManager.config.streams.begin(), configManager.config.streams.end(),
        [&streamId](const StreamConfig& stream) { return stream.id == streamId; });
    if (streamId.empty() || configuredStream == configManager.config.streams.end()) {
        const std::string message = streamId.empty()
            ? "missing stream id"
            : ("stream is not present in saved configuration: " + streamId);
        std::cerr << "Start stream rejected: " << message << std::endl;
        response["result"] = "error";
        response["error"] = message;
        Json::StreamWriterBuilder writer;
        return Json::writeString(writer, response);
    }

    const StreamConfig cfg = *configuredStream;
    if (streamManager.isStopPending(cfg.id)) {
        response["result"] = "error";
        response["error"] = "stream is still stopping; wait for stopped state before Start";
        response["stream_id"] = cfg.id;
        Json::StreamWriterBuilder writer;
        return Json::writeString(writer, response);
    }
    // Only an explicit panel Start lifts the persistent operator-stop gate.
    streamManager.clearOperatorStop(cfg.id);
    std::string startError;
    bool started = streamManager.startStream(cfg, &startError);
    if (!started && streamManager.isStreamActive(cfg.id)) started = true;

    response["stream_id"] = cfg.id;
    if (started) {
        response["result"] = "ok";
        if (!cfg.conditionalAccessClient.empty()) {
            response["ca"] = CardManager::instance().streamState(cfg.id);
        }
    } else {
        const std::string message = startError.empty()
            ? ("Failed to start stream: " + (cfg.name.empty() ? cfg.id : cfg.name))
            : startError;
        std::cerr << "Start stream failed: id=" << cfg.id
                  << " name=" << (cfg.name.empty() ? cfg.id : cfg.name)
                  << " error=" << message << std::endl;
        response["result"] = "error";
        response["error"] = message;
    }

    Json::StreamWriterBuilder writer;
    return Json::writeString(writer, response);
}

std::string HttpServer::handleStopStream(const std::string& body) {
    Json::Value response;
    Json::CharReaderBuilder readerBuilder;
    Json::Value root;
    std::string errs;
    std::istringstream ss(body);
    if (!Json::parseFromStream(readerBuilder, ss, &root, &errs)) {
        const std::string message = "Invalid stop-stream payload: " + errs;
        std::cerr << message << std::endl;
        response["result"] = "error";
        response["error"] = message;
    } else {
        const std::string id = root.get("id", "").asString();
        if (id.empty()) {
            response["result"] = "error";
            response["error"] = "missing stream id";
        } else {
            const bool force = root.get("force", false).asBool();
            const bool stopped = streamManager.stopStreamAsync(id, force);
            const bool configured = std::any_of(
                configManager.config.streams.begin(), configManager.config.streams.end(),
                [&id](const StreamConfig& stream) { return stream.id == id; });
            if (stopped || configured) {
                // A second Stop request can arrive after the stream was
                // removed from the map but before teardown finishes.
                // Do not advertise "stopped" until the worker releases it.
                const bool stopPending = streamManager.isStopPending(id);
                response["result"] = "ok";
                response["already_stopped"] = !stopped && !stopPending;
                response["force_requested"] = force && stopped;
                response["status"] = stopPending ?
                    (streamManager.isForceStopRequested(id) ?
                        "force_stopping" : "stopping") : "stopped";
            } else {
                response["result"] = "error";
                response["error"] = "stream is not configured: " + id;
            }
            response["stream_id"] = id;
        }
    }
    Json::StreamWriterBuilder writer;
    return Json::writeString(writer, response);
}

bool HttpServer::handleRestartProgram(std::string* error) {
    if (error) error->clear();
    // V531: never request our own systemd restart from a child thread in the
    // dvbstreamer5.service cgroup. systemd may kill that whole cgroup while
    // the request is still being issued. A transient timer/service belongs
    // to PID 1, survives the web process shutdown, and starts *after* the
    // API response can reach the browser.
    const auto nonce = static_cast<unsigned long long>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const char* instanceRaw = std::getenv("DVBSTREAMER5_INSTANCE_ID");
    const std::string instanceId = instanceRaw ? instanceRaw : "";
    const bool safeInstance = instanceId.size() <= 32 &&
        std::all_of(instanceId.begin(), instanceId.end(), [](unsigned char ch) {
            return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                   (ch >= '0' && ch <= '9') || ch == '_' || ch == '-';
        });
    if (!safeInstance) {
        if (error) *error = "Invalid current DVBStreamer5 instance identifier";
        return false;
    }
    const std::string service = instanceId.empty()
        ? "dvbstreamer5.service" : "dvbstreamer5@" + instanceId + ".service";
    // V641: preflight fixed trusted paths; older Ubuntu installations
    // without usrmerge can have systemctl only in /bin.
    const auto executable = [](const char* first, const char* second) -> std::string {
        if (::access(first, X_OK) == 0) return first;
        if (::access(second, X_OK) == 0) return second;
        return {};
    };
    const std::string systemctlPath = executable("/usr/bin/systemctl", "/bin/systemctl");
    const std::string systemdRunPath = executable("/usr/bin/systemd-run", "/bin/systemd-run");
    const std::string timeoutPath = executable("/usr/bin/timeout", "/bin/timeout");
    if (systemctlPath.empty() || systemdRunPath.empty() || timeoutPath.empty() ||
        ::access("/bin/sh", X_OK) != 0) {
        if (error) *error = "Required restart executable missing: systemctl, systemd-run, timeout or /bin/sh";
        std::cerr << "PROGRAM RESTART V641 FAILED action=preflight-missing-executable" << std::endl;
        return false;
    }
    // V639: first enqueue STOP to suppress Restart=on-failure. Kill only
    // this unit's cgroup, not every DVBStreamer5 process on the server.
    // A separate synchronous stop is the barrier before starting a new
    // instance; never kill after a restart job could have started it.
    // If a task is stuck in uninterruptible kernel I/O, fail the helper
    // after 15s rather than starting a second copy alongside the old one.
    std::string restartScript = R"restart(/usr/bin/systemctl --no-block stop "$1" && { /usr/bin/systemctl --kill-who=all --signal=SIGKILL kill "$1" || :; } && /usr/bin/timeout 15s /usr/bin/systemctl stop "$1" && /usr/bin/systemctl --no-block start "$1")restart";
    // Substitute only paths from the fixed allowlist above and the validated
    // unit name. No shell dollar parameters reach systemd's ExecStart.
    const auto substitute = [&restartScript](const std::string& from, const std::string& to) {
        for (std::size_t pos = restartScript.find(from); pos != std::string::npos;
             pos = restartScript.find(from, pos + to.size()))
            restartScript.replace(pos, from.size(), to);
    };
    substitute("/usr/bin/systemctl", systemctlPath);
    substitute("/usr/bin/timeout", timeoutPath);
    for (std::size_t pos = restartScript.find("$1"); pos != std::string::npos;
         pos = restartScript.find("$1", pos + service.size()))
        restartScript.replace(pos, 2, service);
    std::cerr << "PROGRAM RESTART V641 REQUEST service=" << service
              << " systemctl=" << systemctlPath
              << " systemd_run=" << systemdRunPath
              << " timeout=" << timeoutPath
              << " unit=dvbstreamer5-panel-restart-" << nonce << std::endl;
    const std::string command =
        systemdRunPath + " --quiet --no-block --on-active=2s "
        "--timer-property=AccuracySec=100ms "
        "--unit=dvbstreamer5-panel-restart-" + std::to_string(nonce) +
        " /bin/sh -c '" + restartScript + "'";
    const int rc = std::system(command.c_str());
    if (rc != 0) {
        std::cerr << "PROGRAM RESTART V641 FAILED"
                  << " action=schedule-independent-systemd-timer"
                  << " rc=" << rc << std::endl;
        if (error) *error = "systemd-run failed (status " + std::to_string(rc) +
            "); check PROGRAM RESTART in the service log";
        return false;
    }
    std::cerr << "PROGRAM RESTART V641 SCHEDULED"
              << " action=independent-forced-stop-start"
              << " delay_s=2 service=" << service
              << " unit=dvbstreamer5-panel-restart-" << nonce
              << std::endl;
    return true;
}

  void HttpServer::handleDeleteStream(const std::string& body) {
    Json::CharReaderBuilder readerBuilder;
    Json::Value root;
    std::string errs;
    std::istringstream ss(body);
    if (!Json::parseFromStream(readerBuilder, ss, &root, &errs)) {
      std::cerr << "Invalid delete-stream payload: " << errs << std::endl;
      return;
    }
    const std::string id = root.get("id", "").asString();
    if (id.empty()) return;
    streamManager.forgetAutoStartRecovery(id);
    streamManager.stopStream(id);
    {
      std::lock_guard<std::mutex> lock(qualityMutex);
      qualitySamples.erase(id);
      qualityLastCompaction.erase(id);
    }
    {
      std::lock_guard<std::mutex> lock(caDecodeUiMutex());
      caDecodeUiMemory().erase(id);
    }
    auto& streams = configManager.config.streams;
    streams.erase(std::remove_if(streams.begin(), streams.end(), [&id](const StreamConfig& stream) {
      return stream.id == id;
    }), streams.end());
    auto& mptsOutputs = configManager.config.mptsOutputs;
    for (auto& output : mptsOutputs) {
      output.services.erase(std::remove_if(output.services.begin(), output.services.end(),
        [&id](const MptsServiceConfig& service) { return service.streamId == id; }),
        output.services.end());
    }
    mptsOutputs.erase(std::remove_if(mptsOutputs.begin(), mptsOutputs.end(),
      [](const MptsOutputConfig& output) { return output.services.empty(); }), mptsOutputs.end());
    configManager.save();
    streamManager.configureMptsOutputs();
  }

  void HttpServer::handleSaveSubscribers(const std::string& body) {
    Json::CharReaderBuilder readerBuilder;
    Json::Value root;
    std::string errs;
    std::istringstream ss(body);
    if (!Json::parseFromStream(readerBuilder, ss, &root, &errs)) {
      std::cerr << "Invalid subscribers payload: " << errs << std::endl;
      return;
    }
    SubscriberListConfig next;
    next.filteringEnabled = root.get("filtering_enabled", false).asBool();
    if (root["blocked_ips"].isArray()) {
      for (const auto& item : root["blocked_ips"]) {
        const std::string ip = normalizeIpAddress(item.asString());
        if (!ip.empty() && std::find(next.blockedIps.begin(), next.blockedIps.end(), ip) == next.blockedIps.end()) {
          next.blockedIps.push_back(ip);
        }
      }
    } else {
      next.blockedIps = configManager.subscribers.blockedIps;
    }
    if (root["subscribers"].isArray()) {
      for (const auto& item : root["subscribers"]) {
        auto subscriber = SubscriberConfig::fromJson(item);
        if (!subscriber.name.empty() && (!subscriber.primaryIp.empty() || !subscriber.backupIp.empty())) {
          next.subscribers.push_back(std::move(subscriber));
        }
      }
    }
    const bool filteringModeChanged = configManager.subscribers.filteringEnabled != next.filteringEnabled;
    if (configManager.subscribers.toJson() == next.toJson()) {
      std::cerr << "Subscriber update unchanged; skipping session reset" << std::endl;
      return;
    }

    configManager.subscribers = std::move(next);
    configManager.saveSubscribers();
    const size_t reset = streamManager.enforceSubscriberAccess();
    if (reset > 0) {
      std::cerr << "Reset unauthorized stream sessions after subscriber update: " << reset << std::endl;
    }
    if (filteringModeChanged) {
      const size_t restarted = streamManager.restartAllSrtOutputs();
      std::cerr << "Restarted SRT outputs after filtering mode change: " << restarted << std::endl;
    }
  }

  void HttpServer::handleResetSubscriber(const std::string& body) {
    Json::CharReaderBuilder readerBuilder;
    Json::Value root;
    std::string errs;
    std::istringstream ss(body);
    if (!Json::parseFromStream(readerBuilder, ss, &root, &errs)) return;
    const std::string name = root.get("name", "").asString();
    for (const auto& subscriber : configManager.subscribers.subscribers) {
      if (subscriber.name != name) continue;
      size_t reset = 0;
      if (!subscriber.primaryIp.empty()) reset += streamManager.resetHttpSessions(subscriber.primaryIp);
      if (!subscriber.backupIp.empty() && subscriber.backupIp != subscriber.primaryIp) {
        reset += streamManager.resetHttpSessions(subscriber.backupIp);
      }
      const size_t restarted = streamManager.restartSrtOutputsForStreams(subscriber.streamIds);
      std::cerr << "Reset subscriber sessions: " << name << " (" << reset
                << "), restarted_srt_outputs=" << restarted << std::endl;
      return;
    }
  }

  void HttpServer::handleBlockStreamClient(const std::string& body, bool blocked) {
    Json::CharReaderBuilder readerBuilder;
    Json::Value root;
    std::string errs;
    std::istringstream ss(body);
    if (!Json::parseFromStream(readerBuilder, ss, &root, &errs)) {
      std::cerr << "Invalid stream client block payload: " << errs << std::endl;
      return;
    }

    const std::string ip = normalizeIpAddress(root.get("ip", "").asString());
    boost::system::error_code addressError;
    boost::asio::ip::make_address(ip, addressError);
    if (ip.empty() || addressError) {
      std::cerr << "Invalid stream client IP: " << ip << std::endl;
      return;
    }

    auto& blockedIps = configManager.subscribers.blockedIps;
    const auto found = std::find(blockedIps.begin(), blockedIps.end(), ip);
    if (blocked && found == blockedIps.end()) {
      blockedIps.push_back(ip);
    } else if (!blocked && found != blockedIps.end()) {
      blockedIps.erase(found);
    } else {
      return;
    }
    configManager.saveSubscribers();

    if (blocked) {
      const size_t reset = streamManager.enforceSubscriberAccess();
      std::cerr << "Blocked stream client " << ip << ", reset_sessions=" << reset << std::endl;
    } else {
      std::cerr << "Unblocked stream client " << ip << std::endl;
    }
  }


