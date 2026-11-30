#pragma once

#include "modelforge/crypto.hpp"
#include "modelforge/database.hpp"
#include "modelforge/event_hub.hpp"
#include "modelforge/settings.hpp"
#include "modelforge/system_service.hpp"
#include "modelforge/task_manager.hpp"

#include <atomic>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace mf {

// Delivery, library batch operations and storage analytics.
//
// Artifacts are the durable record of what a conversion produced. They are
// registered when a task succeeds, can be re-verified, packed into a ZIP bundle
// next to their report, and re-run independently of the task itself.
class OperationsService {
public:
    OperationsService(Database& db, SettingsService& settings, SystemService& system,
                      TaskManager& tasks, EventHub& events);
    ~OperationsService();

    // ---- artifacts -------------------------------------------------------
    // Registers the task's output file (idempotent). Returns the created or
    // existing artifact rows.
    json syncTaskArtifacts(const std::string& taskId);
    json listArtifacts(const std::string& taskId, const std::string& modelId,
                       const std::string& status, int limit);
    json getArtifact(const std::string& id);
    bool verifyArtifact(const std::string& id, std::string& code, std::string& error);
    bool archiveArtifact(const std::string& id, std::string& code, std::string& error);
    bool retryArtifact(const std::string& id, std::string& code, std::string& error);
    bool deleteArtifact(const std::string& id, bool deleteFiles, std::string& error);
    fs::path artifactDownloadPath(const std::string& id) const;
    std::string artifactDownloadName(const std::string& id) const;

    // ---- model library ---------------------------------------------------
    bool batchTag(const std::vector<std::string>& ids, const std::vector<std::string>& add,
                  const std::vector<std::string>& remove, std::string& error);
    bool batchDelete(const std::vector<std::string>& ids, bool deleteFiles, json& result, std::string& error);
    bool batchMove(const std::vector<std::string>& ids, const std::string& targetDir, json& result,
                   std::string& error);
    json modelSpaceStats(const std::string& groupBy);

    // ---- storage analysis ------------------------------------------------
    json storageAnalysis(bool fullHash, int maxFiles);

    // ---- GGUF metadata ---------------------------------------------------
    // Edits one existing fixed-size scalar field through llama.cpp's
    // gguf_set_metadata.py. The file is backed up first and restored if the
    // write or the post-write verification fails.
    bool editGgufMetadata(const std::string& path, const std::string& key, const std::string& value,
                          bool dryRun, json& result, std::string& code, std::string& error);
    bool rollbackGgufMetadata(const std::string& path, const std::string& backupPath,
                              json& result, std::string& error);

    static std::string quickFingerprint(const fs::path& path);

private:
    Database& db_;
    SettingsService& settings_;
    SystemService& system_;
    TaskManager& tasks_;
    EventHub& events_;
    mutable std::mutex mutex_;
    std::thread reaper_;
    std::atomic<bool> stop_{false};

    std::vector<fs::path> storageRoots() const;
    fs::path artifactRoot() const;
    fs::path trashRoot() const;
    std::string insertArtifact(const std::string& taskId, const std::string& modelId,
                               const std::string& kind, const fs::path& path);
    void runArchive(const std::string& id, const fs::path& source, const fs::path& target,
                    const std::string& taskId);
    void reaperLoop();
};

} // namespace mf
