#include "modelforge/types.hpp"

#include "modelforge/util.hpp"

#include <algorithm>

namespace mf {

json AppSettings::toJson() const {
    return json{
        {"pythonPath", pythonPath}, {"convertScript", convertScript}, {"quantizePath", quantizePath},
        {"llamaCliPath", llamaCliPath}, {"llamaServerPath", llamaServerPath}, {"llamaBenchPath", llamaBenchPath},
        {"llamaPplPath", llamaPplPath}, {"pplDataset", pplDataset},
        {"llamaRoot", llamaRoot}, {"llamaBackend", llamaBackend}, {"llamaChannel", llamaChannel},
        {"llamaRepo", llamaRepo},
        {"defaultModelDir", defaultModelDir}, {"datasetsDir", datasetsDir}, {"defaultOutputDir", defaultOutputDir}, {"tempDir", tempDir},
        {"dataDir", dataDir}, {"webRoot", webRoot}, {"bindAddress", bindAddress}, {"port", port},
        {"threads", threads}, {"maxConcurrent", maxConcurrent}, {"autoOpenBrowser", autoOpenBrowser},
        {"logTimestamps", logTimestamps}, {"theme", theme}, {"language", language},
        {"updateChannel", updateChannel}, {"autoCheckUpdates", autoCheckUpdates},
        {"folderWatchEnabled", folderWatchEnabled}, {"watchFolders", watchFolders},
        {"watchIntervalSec", watchIntervalSec}, {"watchAutoConvert", watchAutoConvert},
        {"watchPresetId", watchPresetId},
        {"artifactAutoVerify", artifactAutoVerify}, {"artifactAutoArchive", artifactAutoArchive},
        {"artifactDir", artifactDir}, {"artifactRetentionDays", artifactRetentionDays},
        {"batchOpsEnabled", batchOpsEnabled}, {"batchDeleteToTrash", batchDeleteToTrash},
        {"trashDir", trashDir}, {"trashRetentionDays", trashRetentionDays}, {"batchMaxItems", batchMaxItems},
        {"imatrixEnabled", imatrixEnabled}, {"llamaImatrixPath", llamaImatrixPath},
        {"imatrixDataset", imatrixDataset}, {"imatrixContext", imatrixContext}, {"imatrixChunks", imatrixChunks},
        {"ggufEditEnabled", ggufEditEnabled}, {"ggufPythonPath", ggufPythonPath}, {"ggufBackupDir", ggufBackupDir},
        {"storageScanEnabled", storageScanEnabled}, {"storageHashMode", storageHashMode},
        {"storageMaxFiles", storageMaxFiles}, {"duplicateMinSizeMb", duplicateMinSizeMb},
        {"allowSuspendRunning", allowSuspendRunning}, {"resumeFromStage", resumeFromStage},
        {"mergeOutputDir", mergeOutputDir}, {"mergeDtype", mergeDtype}, {"mergeMaxMemoryGb", mergeMaxMemoryGb},
        {"workflowSchedulerEnabled", workflowSchedulerEnabled}, {"workflowMaxConcurrent", workflowMaxConcurrent},
        {"workflowDefaultRetries", workflowDefaultRetries},
        {"destructiveOpsEnabled", destructiveOpsEnabled}, {"opsConfirmToken", opsConfirmToken}
    };
}

AppSettings AppSettings::fromJson(const json& value, const AppSettings& defaults) {
    AppSettings s = defaults;
    auto str = [&](const char* key, std::string& target) {
        if (value.contains(key) && value[key].is_string()) target = value[key].get<std::string>();
    };
    auto num = [&](const char* key, int& target) {
        if (value.contains(key) && value[key].is_number_integer()) target = value[key].get<int>();
    };
    auto boolean = [&](const char* key, bool& target) {
        if (value.contains(key) && value[key].is_boolean()) target = value[key].get<bool>();
    };
    str("pythonPath", s.pythonPath); str("convertScript", s.convertScript); str("quantizePath", s.quantizePath);
    str("llamaCliPath", s.llamaCliPath); str("llamaServerPath", s.llamaServerPath); str("llamaBenchPath", s.llamaBenchPath);
    str("llamaPplPath", s.llamaPplPath); str("pplDataset", s.pplDataset);
    str("watchPresetId", s.watchPresetId);
    str("llamaRoot", s.llamaRoot); str("llamaBackend", s.llamaBackend); str("llamaChannel", s.llamaChannel);
    str("llamaRepo", s.llamaRepo);
    str("defaultModelDir", s.defaultModelDir); str("datasetsDir", s.datasetsDir);
    str("defaultOutputDir", s.defaultOutputDir); str("tempDir", s.tempDir);
    str("webRoot", s.webRoot); str("bindAddress", s.bindAddress); str("theme", s.theme); str("language", s.language);
    str("updateChannel", s.updateChannel);
    boolean("autoCheckUpdates", s.autoCheckUpdates);
    num("port", s.port); num("threads", s.threads); num("maxConcurrent", s.maxConcurrent);
    boolean("autoOpenBrowser", s.autoOpenBrowser); boolean("logTimestamps", s.logTimestamps);
    boolean("folderWatchEnabled", s.folderWatchEnabled);
    boolean("watchAutoConvert", s.watchAutoConvert);
    num("watchIntervalSec", s.watchIntervalSec);
    boolean("artifactAutoVerify", s.artifactAutoVerify); boolean("artifactAutoArchive", s.artifactAutoArchive);
    str("artifactDir", s.artifactDir); num("artifactRetentionDays", s.artifactRetentionDays);
    boolean("batchOpsEnabled", s.batchOpsEnabled); boolean("batchDeleteToTrash", s.batchDeleteToTrash);
    str("trashDir", s.trashDir); num("trashRetentionDays", s.trashRetentionDays); num("batchMaxItems", s.batchMaxItems);
    boolean("imatrixEnabled", s.imatrixEnabled); str("llamaImatrixPath", s.llamaImatrixPath);
    str("imatrixDataset", s.imatrixDataset); num("imatrixContext", s.imatrixContext); num("imatrixChunks", s.imatrixChunks);
    boolean("ggufEditEnabled", s.ggufEditEnabled); str("ggufPythonPath", s.ggufPythonPath); str("ggufBackupDir", s.ggufBackupDir);
    boolean("storageScanEnabled", s.storageScanEnabled); str("storageHashMode", s.storageHashMode);
    num("storageMaxFiles", s.storageMaxFiles); num("duplicateMinSizeMb", s.duplicateMinSizeMb);
    boolean("allowSuspendRunning", s.allowSuspendRunning); boolean("resumeFromStage", s.resumeFromStage);
    str("mergeOutputDir", s.mergeOutputDir); str("mergeDtype", s.mergeDtype); num("mergeMaxMemoryGb", s.mergeMaxMemoryGb);
    boolean("workflowSchedulerEnabled", s.workflowSchedulerEnabled); num("workflowMaxConcurrent", s.workflowMaxConcurrent);
    num("workflowDefaultRetries", s.workflowDefaultRetries);
    boolean("destructiveOpsEnabled", s.destructiveOpsEnabled); str("opsConfirmToken", s.opsConfirmToken);
    if (value.contains("watchFolders") && value["watchFolders"].is_array()) {
        s.watchFolders.clear();
        for (const auto& item : value["watchFolders"]) if (item.is_string()) s.watchFolders.push_back(item.get<std::string>());
    }
    if (s.bindAddress != "127.0.0.1" && s.bindAddress != "localhost") s.bindAddress = "127.0.0.1";
    static const std::vector<std::string> backends{"auto", "cpu", "cuda", "vulkan", "rocm", "sycl", "openvino", "opencl"};
    if (std::find(backends.begin(), backends.end(), toLower(s.llamaBackend)) == backends.end()) s.llamaBackend = "auto";
    else s.llamaBackend = toLower(s.llamaBackend);
    if (s.theme != "light" && s.theme != "system") s.theme = "dark";
    if (s.language != "en-US") s.language = "zh-CN";
    const std::string updateChannel = toLower(s.updateChannel);
    s.updateChannel = (updateChannel == "nightly" || updateChannel == "auto") ? updateChannel : "stable";
    const std::string channel = toLower(s.llamaChannel);
    s.llamaChannel = (channel == "stable" || channel == "nightly") ? channel : "auto";
    if (s.llamaRepo.empty()) s.llamaRepo = "ggml-org/llama.cpp";
    if (s.port < 1024 || s.port > 65535) s.port = defaults.port;
    if (s.maxConcurrent < 1) s.maxConcurrent = 1;
    if (s.maxConcurrent > 8) s.maxConcurrent = 8;
    if (s.threads < 0 || s.threads > 512) s.threads = defaults.threads;
    if (s.watchIntervalSec < 5) s.watchIntervalSec = 5;
    if (s.watchIntervalSec > 3600) s.watchIntervalSec = 3600;
    if (s.artifactRetentionDays < 1) s.artifactRetentionDays = 1;
    if (s.artifactRetentionDays > 3650) s.artifactRetentionDays = 3650;
    if (s.trashRetentionDays < 1) s.trashRetentionDays = 1;
    if (s.trashRetentionDays > 3650) s.trashRetentionDays = 3650;
    if (s.batchMaxItems < 1) s.batchMaxItems = 1;
    if (s.batchMaxItems > 5000) s.batchMaxItems = 5000;
    if (s.imatrixContext < 64) s.imatrixContext = 64;
    if (s.imatrixContext > 131072) s.imatrixContext = 131072;
    if (s.imatrixChunks < 1) s.imatrixChunks = 1;
    if (s.imatrixChunks > 4096) s.imatrixChunks = 4096;
    if (s.storageHashMode != "full") s.storageHashMode = "quick";
    if (s.storageMaxFiles < 100) s.storageMaxFiles = 100;
    if (s.storageMaxFiles > 200000) s.storageMaxFiles = 200000;
    if (s.duplicateMinSizeMb < 1) s.duplicateMinSizeMb = 1;
    if (s.duplicateMinSizeMb > 1048576) s.duplicateMinSizeMb = 1048576;
    const std::string mergeDtype = toLower(s.mergeDtype);
    s.mergeDtype = (mergeDtype == "f32" || mergeDtype == "bf16") ? mergeDtype : "f16";
    if (s.mergeMaxMemoryGb < 1) s.mergeMaxMemoryGb = 1;
    if (s.mergeMaxMemoryGb > 1024) s.mergeMaxMemoryGb = 1024;
    if (s.workflowMaxConcurrent < 1) s.workflowMaxConcurrent = 1;
    if (s.workflowMaxConcurrent > 4) s.workflowMaxConcurrent = 4;
    if (s.workflowDefaultRetries < 0) s.workflowDefaultRetries = 0;
    if (s.workflowDefaultRetries > 10) s.workflowDefaultRetries = 10;
    return s;
}

json EngineCapabilities::toJson() const {
    json result{
        {"pythonAvailable", pythonAvailable}, {"pythonDependenciesReady", pythonDependenciesReady},
        {"convertScriptAvailable", convertScriptAvailable}, {"quantizeAvailable", quantizeAvailable},
        {"cliAvailable", cliAvailable}, {"serverAvailable", serverAvailable}, {"benchAvailable", benchAvailable},
        {"pplAvailable", pplAvailable}, {"imatrixAvailable", imatrixAvailable},
        {"pythonVersion", pythonVersion}, {"pythonDependencyError", pythonDependencyError},
        {"convertScriptVersion", convertScriptVersion}, {"quantizeVersion", quantizeVersion},
        {"quantizePath", quantizePath}, {"convertScriptPath", convertScriptPath}, {"cliPath", cliPath},
        {"benchPath", benchPath}, {"pplPath", pplPath}, {"imatrixPath", imatrixPath}, {"quantTypes", quantTypes}, {"conversionTypes", conversionTypes},
        {"supportedArchitectures", supportedArchitectures}, {"issues", issues}
    };
    const bool ready = convertScriptAvailable && pythonDependenciesReady && quantizeAvailable;
    result["conversionReady"] = ready;
    result["ready"] = ready;
    return result;
}

json ConversionParams::toJson() const {
    json result{
        {"modelId", modelId}, {"inputPath", inputPath}, {"outputDir", outputDir}, {"outputName", outputName},
        {"outType", outType}, {"quantType", quantType}, {"tempDir", tempDir}, {"modelName", modelName},
        {"overwrite", overwrite}, {"keepIntermediate", keepIntermediate}, {"keepTemp", keepTemp},
        {"verify", verify}, {"deepVerify", deepVerify}, {"computeSha256", computeSha256},
        {"useTempFile", useTempFile}, {"noLazy", noLazy}, {"useImatrix", useImatrix},
        {"imatrixPath", imatrixPath}, {"calibrationDataset", calibrationDataset},
        {"imatrixContext", imatrixContext}, {"imatrixChunks", imatrixChunks},
        {"threads", threads}, {"priority", priority},
        {"extra", extra}
    };
    return result;
}

ConversionParams ConversionParams::fromJson(const json& value) {
    ConversionParams p;
    auto str = [&](const char* key, std::string& target) {
        if (value.contains(key) && value[key].is_string()) target = value[key].get<std::string>();
    };
    auto boolean = [&](const char* key, bool& target) {
        if (value.contains(key) && value[key].is_boolean()) target = value[key].get<bool>();
    };
    auto integer = [&](const char* key, int& target) {
        if (value.contains(key) && value[key].is_number_integer()) target = value[key].get<int>();
    };
    str("modelId", p.modelId); str("inputPath", p.inputPath); str("outputDir", p.outputDir);
    str("outputName", p.outputName); str("outType", p.outType); str("quantType", p.quantType);
    str("tempDir", p.tempDir); str("modelName", p.modelName);
    boolean("overwrite", p.overwrite); boolean("keepIntermediate", p.keepIntermediate);
    boolean("keepTemp", p.keepTemp); boolean("verify", p.verify); boolean("deepVerify", p.deepVerify);
    boolean("computeSha256", p.computeSha256); boolean("useTempFile", p.useTempFile); boolean("noLazy", p.noLazy);
    boolean("useImatrix", p.useImatrix);
    str("imatrixPath", p.imatrixPath); str("calibrationDataset", p.calibrationDataset);
    integer("imatrixContext", p.imatrixContext); integer("imatrixChunks", p.imatrixChunks);
    integer("threads", p.threads); integer("priority", p.priority);
    if (value.contains("extra") && value["extra"].is_object()) p.extra = value["extra"];
    return p;
}

json TaskRecord::toJson() const {
    json result{
        {"id", id}, {"modelId", modelId}, {"modelName", modelName}, {"status", status}, {"stage", stage},
        {"progress", progress}, {"progressMode", progressMode}, {"priority", priority},
        {"inputPath", inputPath}, {"outputPath", outputPath}, {"outputSize", outputSize},
        {"createdAt", createdAt}, {"startedAt", startedAt}, {"finishedAt", finishedAt}, {"elapsedMs", elapsedMs},
        {"errorCode", errorCode}, {"errorMessage", errorMessage}, {"sha256", sha256},
        {"logsPath", logsPath}, {"params", params.toJson()}
    };
    if (!verificationJson.empty()) {
        try { result["verification"] = json::parse(verificationJson); } catch (...) {}
    }
    return result;
}

} // namespace mf
