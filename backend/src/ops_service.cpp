#include "modelforge/ops_service.hpp"

#include "modelforge/util.hpp"
#include "modelforge/logger.hpp"
#include "modelforge/gguf_reader.hpp"
#include "modelforge/process_runner.hpp"

#include <algorithm>
#include <fstream>
#include <set>
#include <sstream>

namespace mf {

namespace {

std::string shortId(const std::string& id) {
    return id.size() > 8 ? id.substr(id.size() - 8) : id;
}

uint64_t directoryBytes(const fs::path& dir, int& files, int maxFiles) {
    std::error_code ec;
    uint64_t total = 0;
    if (!fs::is_directory(dir, ec)) return 0;
    for (auto it = fs::recursive_directory_iterator(dir, fs::directory_options::skip_permission_denied, ec);
         it != fs::recursive_directory_iterator() && files < maxFiles; it.increment(ec)) {
        if (ec) break;
        if (!it->is_regular_file(ec)) continue;
        total += it->file_size(ec);
        ++files;
    }
    return total;
}

// ---------------------------------------------------------------- ZIP (store)
uint32_t crc32Table[256];
bool crcReady = false;
void initCrc() {
    if (crcReady) return;
    for (uint32_t i = 0; i < 256; ++i) {
        uint32_t c = i;
        for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        crc32Table[i] = c;
    }
    crcReady = true;
}
uint32_t crc32(const void* data, size_t len, uint32_t crc = 0xFFFFFFFFu) {
    initCrc();
    const unsigned char* p = static_cast<const unsigned char*>(data);
    for (size_t i = 0; i < len; ++i) crc = (crc >> 8) ^ crc32Table[(crc ^ p[i]) & 0xFF];
    return crc;
}
void put16(std::ofstream& out, uint16_t v) { out.write(reinterpret_cast<const char*>(&v), 2); }
void put32(std::ofstream& out, uint32_t v) { out.write(reinterpret_cast<const char*>(&v), 4); }

struct ZipEntry {
    std::string name;
    uint64_t size = 0;
    uint32_t crc = 0;
    uint32_t offset = 0;
};

bool addZipFile(std::ofstream& out, std::vector<ZipEntry>& entries, const std::string& name,
                const fs::path& path, std::string& error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) { error = "无法读取待归档文件：" + pathToUtf8(path); return false; }
    std::error_code ec;
    const uint64_t size = fs::file_size(path, ec);
    if (ec || size > 0xFFFFFFFFull) { error = "文件过大或无法读取：" + pathToUtf8(path); return false; }
    ZipEntry entry;
    entry.name = name;
    entry.size = size;
    entry.offset = static_cast<uint32_t>(out.tellp());
    put32(out, 0x04034b50); put16(out, 20); put16(out, 0); put16(out, 0);
    put16(out, 0); put16(out, 0x21);
    put32(out, 0); put32(out, static_cast<uint32_t>(size)); put32(out, static_cast<uint32_t>(size));
    put16(out, static_cast<uint16_t>(name.size())); put16(out, 0);
    out.write(name.data(), static_cast<std::streamsize>(name.size()));
    char buffer[1 << 16];
    uint32_t crc = 0xFFFFFFFFu;
    while (in) {
        in.read(buffer, sizeof(buffer));
        const std::streamsize got = in.gcount();
        if (got <= 0) break;
        crc = crc32(buffer, static_cast<size_t>(got), crc);
        out.write(buffer, got);
    }
    entry.crc = crc ^ 0xFFFFFFFFu;
    entries.push_back(entry);
    return true;
}

bool addZipData(std::ofstream& out, std::vector<ZipEntry>& entries, const std::string& name,
                const std::string& data) {
    ZipEntry entry;
    entry.name = name;
    entry.size = data.size();
    entry.offset = static_cast<uint32_t>(out.tellp());
    put32(out, 0x04034b50); put16(out, 20); put16(out, 0); put16(out, 0);
    put16(out, 0); put16(out, 0x21);
    put32(out, 0); put32(out, static_cast<uint32_t>(data.size())); put32(out, static_cast<uint32_t>(data.size()));
    put16(out, static_cast<uint16_t>(name.size())); put16(out, 0);
    out.write(name.data(), static_cast<std::streamsize>(name.size()));
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
    uint32_t crc = crc32(data.data(), data.size()) ^ 0xFFFFFFFFu;
    entry.crc = crc;
    entries.push_back(entry);
    return true;
}

bool finishZip(std::ofstream& out, const std::vector<ZipEntry>& entries, std::string& error) {
    const uint32_t centralOffset = static_cast<uint32_t>(out.tellp());
    for (const auto& entry : entries) {
        put32(out, 0x02014b50); put16(out, 20); put16(out, 20); put16(out, 0); put16(out, 0);
        put16(out, 0); put16(out, 0x21);
        put32(out, entry.crc); put32(out, static_cast<uint32_t>(entry.size));
        put32(out, static_cast<uint32_t>(entry.size));
        put16(out, static_cast<uint16_t>(entry.name.size())); put16(out, 0); put16(out, 0);
        put16(out, 0); put16(out, 0); put32(out, 0); put32(out, entry.offset);
        out.write(entry.name.data(), static_cast<std::streamsize>(entry.name.size()));
    }
    const uint32_t centralSize = static_cast<uint32_t>(out.tellp()) - centralOffset;
    put32(out, 0x06054b50); put16(out, 0); put16(out, 0);
    put16(out, static_cast<uint16_t>(entries.size())); put16(out, static_cast<uint16_t>(entries.size()));
    put32(out, centralSize); put32(out, centralOffset); put16(out, 0);
    out.flush();
    if (!out) { error = "写入 ZIP 失败"; return false; }
    return true;
}

} // namespace

OperationsService::OperationsService(Database& db, SettingsService& settings, SystemService& system,
                                     TaskManager& tasks, EventHub& events)
    : db_(db), settings_(settings), system_(system), tasks_(tasks), events_(events) {}

OperationsService::~OperationsService() {
    stop_ = true;
}

fs::path OperationsService::artifactRoot() const {
    const AppSettings s = settings_.get();
    if (!s.artifactDir.empty()) return pathFromUtf8(s.artifactDir);
    return settings_.dataDir() / "artifacts";
}

fs::path OperationsService::trashRoot() const {
    const AppSettings s = settings_.get();
    if (!s.trashDir.empty()) return pathFromUtf8(s.trashDir);
    return settings_.dataDir() / "trash";
}

std::vector<fs::path> OperationsService::storageRoots() const {
    const AppSettings s = settings_.get();
    std::vector<fs::path> roots;
    if (!s.defaultModelDir.empty()) roots.push_back(pathFromUtf8(s.defaultModelDir));
    if (!s.defaultOutputDir.empty()) roots.push_back(pathFromUtf8(s.defaultOutputDir));
    if (!s.datasetsDir.empty()) roots.push_back(pathFromUtf8(s.datasetsDir));
    if (roots.empty()) roots.push_back(settings_.dataDir());
    return roots;
}

std::string OperationsService::quickFingerprint(const fs::path& path) {
    std::error_code ec;
    const uint64_t size = fs::file_size(path, ec);
    if (ec) return "";
    Sha256 hash;
    const uint64_t header = static_cast<uint64_t>(size);
    hash.update(&header, sizeof(header));
    std::ifstream in(path, std::ios::binary);
    if (!in) return "";
    std::vector<char> buffer(64 * 1024);
    in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
    hash.update(buffer.data(), static_cast<size_t>(in.gcount()));
    if (size > buffer.size()) {
        in.seekg(static_cast<std::streamoff>(size > buffer.size() ? size - buffer.size() : 0));
        in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        hash.update(buffer.data(), static_cast<size_t>(in.gcount()));
    }
    return hash.hexDigest();
}

// ---------------------------------------------------------------- artifacts
std::string OperationsService::insertArtifact(const std::string& taskId, const std::string& modelId,
                                              const std::string& kind, const fs::path& path) {
    const std::string id = newId("art");
    std::error_code ec;
    const uint64_t size = fs::file_size(path, ec);
    db_.query("INSERT INTO artifacts(id,task_id,model_id,kind,path,size,status,created_at,updated_at) "
              "VALUES(?,?,?,?,?,?, 'PENDING', ?, ?)",
              {id, taskId, modelId, kind, pathToUtf8(path), static_cast<int64_t>(ec ? 0 : size), isoNow(), isoNow()});
    return id;
}

json OperationsService::syncTaskArtifacts(const std::string& taskId) {
    json created = json::array();
    const auto rows = db_.query("SELECT id,model_id,status,output_path,imatrix_path FROM conversion_tasks WHERE id=?", {taskId});
    if (rows.empty()) return created;
    if (rows[0].value("status", "") != "SUCCEEDED") return created;
    const std::string output = rows[0].value("output_path", "");
    if (output.empty()) return created;
    std::error_code ec;
    if (!fs::is_regular_file(pathFromUtf8(output), ec)) return created;
    const auto existing = db_.query("SELECT id FROM artifacts WHERE task_id=? AND path=?", {taskId, output});
    if (!existing.empty()) {
        created.push_back(getArtifact(existing[0].value("id", "")));
        return created;
    }
    const std::string id = insertArtifact(taskId, rows[0].value("model_id", ""), "gguf", pathFromUtf8(output));
    const std::string imatrix = rows[0].value("imatrix_path", "");
    if (!imatrix.empty()) {
        std::error_code iec;
        if (fs::is_regular_file(pathFromUtf8(imatrix), iec)) {
            const auto exists = db_.query("SELECT id FROM artifacts WHERE task_id=? AND kind='imatrix'", {taskId});
            if (exists.empty()) insertArtifact(taskId, rows[0].value("model_id", ""), "imatrix", pathFromUtf8(imatrix));
        }
    }
    const AppSettings s = settings_.get();
    if (s.artifactAutoVerify) {
        std::string code, error;
        verifyArtifact(id, code, error);
    }
    created.push_back(getArtifact(id));
    events_.publish(json{{"type", "artifact.created"}, {"taskId", taskId}, {"artifactId", id}});
    return created;
}

json OperationsService::getArtifact(const std::string& id) {
    const auto rows = db_.query("SELECT * FROM artifacts WHERE id=?", {id});
    if (rows.empty()) return nullptr;
    return rows[0];
}

json OperationsService::listArtifacts(const std::string& taskId, const std::string& modelId,
                                      const std::string& status, int limit) {
    std::string sql = "SELECT * FROM artifacts WHERE 1=1";
    std::vector<json> params;
    if (!taskId.empty()) { sql += " AND task_id=?"; params.push_back(taskId); }
    if (!modelId.empty()) { sql += " AND model_id=?"; params.push_back(modelId); }
    if (!status.empty()) { sql += " AND status=?"; params.push_back(status); }
    sql += " ORDER BY created_at DESC LIMIT ?";
    params.push_back(std::max(1, std::min(limit, 1000)));
    json items = db_.query(sql, params);
    json stats{{"total", items.size()}, {"verified", 0}, {"archived", 0}, {"failed", 0}};
    for (const auto& item : items) {
        const std::string st = item.value("status", "");
        if (st == "VERIFIED") stats["verified"] = stats["verified"].get<int>() + 1;
        else if (st == "ARCHIVED") stats["archived"] = stats["archived"].get<int>() + 1;
        else if (st == "FAILED" || st == "MISSING") stats["failed"] = stats["failed"].get<int>() + 1;
    }
    return json{{"items", items}, {"stats", stats}};
}

bool OperationsService::verifyArtifact(const std::string& id, std::string& code, std::string& error) {
    const auto rows = db_.query("SELECT path,sha256 FROM artifacts WHERE id=?", {id});
    if (rows.empty()) { code = "ARTIFACT_NOT_FOUND"; error = "产物不存在"; return false; }
    const fs::path path = pathFromUtf8(rows[0].value("path", ""));
    std::error_code ec;
    if (!fs::is_regular_file(path, ec)) {
        db_.query("UPDATE artifacts SET status='MISSING',error=?,updated_at=? WHERE id=?",
                  {"文件已不存在", isoNow(), id});
        code = "ARTIFACT_MISSING"; error = "产物文件已不存在";
        return false;
    }
    const std::string digest = sha256File(path);
    const std::string expected = toLower(rows[0].value("sha256", ""));
    if (!expected.empty() && !digest.empty() && expected != digest) {
        db_.query("UPDATE artifacts SET status='FAILED',sha256=?,error=?,updated_at=? WHERE id=?",
                  {digest, "SHA256 与记录不一致", isoNow(), id});
        code = "ARTIFACT_CHECKSUM_MISMATCH"; error = "SHA256 与记录不一致";
        return false;
    }
    db_.query("UPDATE artifacts SET status='VERIFIED',sha256=?,verified_at=?,error='',updated_at=? WHERE id=?",
              {digest, isoNow(), isoNow(), id});
    events_.publish(json{{"type", "artifact.verified"}, {"artifactId", id}, {"sha256", digest}});
    return true;
}

bool OperationsService::archiveArtifact(const std::string& id, std::string& code, std::string& error) {
    try {
        Logger::instance().info("[artifact] archive start " + id);
        const auto rows = db_.query("SELECT * FROM artifacts WHERE id=?", {id});
        if (rows.empty()) { code = "ARTIFACT_NOT_FOUND"; error = "产物不存在"; return false; }
        if (rows[0].value("status", "") == "ARCHIVING") { code = "ARTIFACT_BUSY"; error = "正在归档"; return false; }
        const fs::path source = pathFromUtf8(rows[0].value("path", ""));
        std::error_code ec;
        if (!fs::is_regular_file(source, ec)) { code = "ARTIFACT_MISSING"; error = "产物文件已不存在"; return false; }
        fs::create_directories(artifactRoot(), ec);
        const std::string name = sanitizeFileName(rows[0].value("task_id", "task")) + ".zip";
        const fs::path target = artifactRoot() / name;
        db_.query("UPDATE artifacts SET status='ARCHIVING',archive_path=?,updated_at=? WHERE id=?",
                  {pathToUtf8(target), isoNow(), id});
        const std::string taskId = rows[0].value("task_id", "");
        std::thread([this, id, source, target, taskId]() { runArchive(id, source, target, taskId); }).detach();
        Logger::instance().info("[artifact] archive queued " + id);
        code.clear();
        error.clear();
        return true;
    } catch (const std::exception& e) {
        Logger::instance().error("[artifact] archive exception " + std::string(e.what()));
        code = "ARCHIVE_START_FAILED";
        error = std::string("无法开始归档：") + e.what();
        return false;
    }
}

void OperationsService::runArchive(const std::string& id, const fs::path& source, const fs::path& target,
                                   const std::string& taskId) {
    std::string error;
    std::ofstream out(target, std::ios::binary);
    std::vector<ZipEntry> entries;
    bool ok = out.good();
    if (!ok) error = "无法创建归档文件：" + pathToUtf8(target);
    if (ok) ok = addZipFile(out, entries, source.filename().u8string(), source, error);
    json report = tasks_.result(taskId);
    std::string sums;
    if (ok) {
        const std::string digest = sha256File(source);
        sums = digest + "  " + source.filename().u8string() + "\n";
        addZipData(out, entries, "SHA256SUMS.txt", sums);
        addZipData(out, entries, "report.json", report.dump(2));
        ok = finishZip(out, entries, error);
    }
    out.close();
    if (!ok) {
        std::error_code ec;
        fs::remove(target, ec);
        db_.query("UPDATE artifacts SET status='FAILED',error=?,updated_at=? WHERE id=?",
                  {error.empty() ? "归档失败" : error, isoNow(), id});
        events_.publish(json{{"type", "artifact.archive_failed"}, {"artifactId", id}, {"message", error}});
        return;
    }
    std::error_code ec;
    db_.query("UPDATE artifacts SET status='ARCHIVED',archive_path=?,error='',updated_at=? WHERE id=?",
              {pathToUtf8(target), isoNow(), id});
    events_.publish(json{{"type", "artifact.archived"}, {"artifactId", id}, {"path", pathToUtf8(target)}});
}

bool OperationsService::retryArtifact(const std::string& id, std::string& code, std::string& error) {
    const auto rows = db_.query("SELECT status FROM artifacts WHERE id=?", {id});
    if (rows.empty()) { code = "ARTIFACT_NOT_FOUND"; error = "产物不存在"; return false; }
    if (!verifyArtifact(id, code, error)) return false;
    if (settings_.get().artifactAutoArchive) return archiveArtifact(id, code, error);
    return true;
}

bool OperationsService::deleteArtifact(const std::string& id, bool deleteFiles, std::string& error) {
    const auto rows = db_.query("SELECT path,archive_path FROM artifacts WHERE id=?", {id});
    if (rows.empty()) { error = "产物不存在"; return false; }
    if (deleteFiles) {
        std::error_code ec;
        fs::remove(pathFromUtf8(rows[0].value("path", "")), ec);
        fs::remove(pathFromUtf8(rows[0].value("archive_path", "")), ec);
    }
    db_.query("DELETE FROM artifacts WHERE id=?", {id});
    return true;
}

fs::path OperationsService::artifactDownloadPath(const std::string& id) const {
    const auto rows = db_.query("SELECT path,archive_path FROM artifacts WHERE id=?", {id});
    if (rows.empty()) return {};
    const std::string archive = rows[0].value("archive_path", "");
    std::error_code ec;
    if (!archive.empty() && fs::is_regular_file(pathFromUtf8(archive), ec)) return pathFromUtf8(archive);
    return pathFromUtf8(rows[0].value("path", ""));
}

std::string OperationsService::artifactDownloadName(const std::string& id) const {
    return artifactDownloadPath(id).filename().u8string();
}

// ---------------------------------------------------------------- batch
bool OperationsService::batchTag(const std::vector<std::string>& ids, const std::vector<std::string>& add,
                                 const std::vector<std::string>& remove, std::string& error) {
    if (!settings_.get().batchOpsEnabled) { error = "批量操作已在设置中关闭"; return false; }
    if (ids.empty()) { error = "未选择模型"; return false; }
    if (static_cast<int>(ids.size()) > settings_.get().batchMaxItems) { error = "超过批量操作上限"; return false; }
    for (const auto& id : ids) {
        const auto rows = db_.query("SELECT tags FROM models WHERE id=?", {id});
        if (rows.empty()) continue;
        std::set<std::string> tags;
        std::stringstream in(rows[0].value("tags", ""));
        std::string item;
        while (std::getline(in, item, ',')) {
            item = trim(item);
            if (!item.empty()) tags.insert(item);
        }
        for (const auto& value : remove) tags.erase(trim(value));
        for (const auto& value : add) if (!trim(value).empty()) tags.insert(trim(value));
        std::string joined;
        for (const auto& tag : tags) joined += (joined.empty() ? "" : ",") + tag;
        db_.query("UPDATE models SET tags=?,updated_at=? WHERE id=?", {joined, isoNow(), id});
    }
    return true;
}

bool OperationsService::batchDelete(const std::vector<std::string>& ids, bool deleteFiles, json& result,
                                    std::string& error) {
    const AppSettings s = settings_.get();
    if (!s.batchOpsEnabled || !s.destructiveOpsEnabled) { error = "批量删除已被设置禁用"; return false; }
    if (ids.empty()) { error = "未选择模型"; return false; }
    if (static_cast<int>(ids.size()) > s.batchMaxItems) { error = "超过批量操作上限"; return false; }
    result = json{{"deleted", json::array()}, {"failed", json::array()}, {"freedBytes", 0}};
    uint64_t freed = 0;
    for (const auto& id : ids) {
        const auto model = db_.query("SELECT name,path FROM models WHERE id=?", {id});
        if (model.empty()) {
            result["failed"].push_back(json{{"id", id}, {"message", "模型不存在"}});
            continue;
        }
        const auto sizeRow = db_.query("SELECT COALESCE(SUM(size),0) AS bytes FROM model_files WHERE model_id=?", {id});
        const uint64_t modelBytes = sizeRow.empty() ? 0 : sizeRow[0].value("bytes", 0ull);
        if (deleteFiles && s.batchDeleteToTrash) {
            const fs::path source = pathFromUtf8(model[0].value("path", ""));
            std::error_code ec;
            if (fs::is_directory(source, ec)) {
                const fs::path target = trashRoot() / (isoNow().substr(0, 10)) / (shortId(id) + "-" + source.filename().u8string());
                fs::create_directories(target.parent_path(), ec);
                fs::rename(source, target, ec);
                if (ec) {
                    result["failed"].push_back(json{{"id", id}, {"message", "移入回收站失败：" + ec.message()}});
                    continue;
                }
                freed += modelBytes;
            }
            const auto deletion = system_.deleteModel(id, false);
            if (!deletion.ok) {
                result["failed"].push_back(json{{"id", id}, {"message", deletion.message}});
                continue;
            }
        } else {
            const auto deletion = system_.deleteModel(id, deleteFiles);
            if (!deletion.ok) {
                result["failed"].push_back(json{{"id", id}, {"message", deletion.message}});
                continue;
            }
            freed += modelBytes;
        }
        result["deleted"].push_back(id);
        events_.publish(json{{"type", "model.batch_deleted"}, {"modelId", id}});
    }
    result["freedBytes"] = freed;
    return result["failed"].empty();
}

bool OperationsService::batchMove(const std::vector<std::string>& ids, const std::string& targetDir,
                                  json& result, std::string& error) {
    const AppSettings s = settings_.get();
    if (!s.batchOpsEnabled || !s.destructiveOpsEnabled) { error = "批量移动已被设置禁用"; return false; }
    if (targetDir.empty()) { error = "目标目录不能为空"; return false; }
    std::error_code ec;
    fs::create_directories(pathFromUtf8(targetDir), ec);
    if (!fs::is_directory(pathFromUtf8(targetDir), ec)) { error = "目标目录不可用"; return false; }
    result = json{{"moved", json::array()}, {"failed", json::array()}};
    for (const auto& id : ids) {
        const auto rows = db_.query("SELECT name,path FROM models WHERE id=?", {id});
        if (rows.empty()) { result["failed"].push_back(json{{"id", id}, {"message", "模型不存在"}}); continue; }
        const fs::path source = pathFromUtf8(rows[0].value("path", ""));
        const fs::path target = pathFromUtf8(targetDir) / source.filename();
        if (fs::exists(target, ec)) {
            result["failed"].push_back(json{{"id", id}, {"message", "目标已存在同名目录"}});
            continue;
        }
        fs::rename(source, target, ec);
        if (ec) {
            result["failed"].push_back(json{{"id", id}, {"message", "移动失败（可能跨磁盘）：" + ec.message()}});
            continue;
        }
        const std::string oldPrefix = pathToUtf8(source);
        const std::string newPrefix = pathToUtf8(target);
        db_.query("UPDATE models SET path=?,updated_at=? WHERE id=?", {newPrefix, isoNow(), id});
        const auto files = db_.query("SELECT id,path FROM model_files WHERE model_id=?", {id});
        for (const auto& file : files) {
            std::string p = file.value("path", "");
            if (p.rfind(oldPrefix, 0) == 0) p = newPrefix + p.substr(oldPrefix.size());
            db_.query("UPDATE model_files SET path=? WHERE id=?", {p, file.value("id", 0)});
        }
        result["moved"].push_back(json{{"id", id}, {"path", newPrefix}});
        events_.publish(json{{"type", "model.batch_moved"}, {"modelId", id}, {"path", newPrefix}});
    }
    return result["failed"].empty();
}

json OperationsService::modelSpaceStats(const std::string& groupBy) {
    const auto models = db_.query("SELECT id,name,path,total_size,tags FROM models ORDER BY total_size DESC");
    std::map<std::string, json> groups;
    uint64_t total = 0;
    for (const auto& model : models) {
        const uint64_t size = model.value("total_size", 0ull);
        total += size;
        std::string key;
        if (groupBy == "size") {
            const double gb = static_cast<double>(size) / (1024.0 * 1024.0 * 1024.0);
            key = gb < 1 ? "<1 GB" : gb < 4 ? "1-4 GB" : gb < 8 ? "4-8 GB" : gb < 16 ? "8-16 GB" : ">=16 GB";
        } else if (groupBy == "tag") {
            key = model.value("tags", "").empty() ? "未标记" : model.value("tags", "");
        } else {
            const fs::path p = pathFromUtf8(model.value("path", ""));
            key = pathToUtf8(p.parent_path());
        }
        if (!groups.count(key)) groups[key] = json{{"key", key}, {"count", 0}, {"bytes", 0}, {"models", json::array()}};
        groups[key]["count"] = groups[key]["count"].get<int>() + 1;
        groups[key]["bytes"] = groups[key]["bytes"].get<uint64_t>() + size;
        groups[key]["models"].push_back(json{{"id", model.value("id", "")}, {"name", model.value("name", "")},
                                             {"bytes", size}});
    }
    json list = json::array();
    for (auto& entry : groups) list.push_back(entry.second);
    std::sort(list.begin(), list.end(), [](const json& a, const json& b) {
        return a.value("bytes", 0ull) > b.value("bytes", 0ull);
    });
    return json{{"groupBy", groupBy}, {"totalBytes", total}, {"modelCount", models.size()}, {"groups", list}};
}


// ---------------------------------------------------------------- GGUF edit
bool OperationsService::editGgufMetadata(const std::string& path, const std::string& key,
                                         const std::string& value, bool dryRun, json& result,
                                         std::string& code, std::string& error) {
    const AppSettings s = settings_.get();
    if (!s.ggufEditEnabled) { code = "GGUF_EDIT_DISABLED"; error = "GGUF 元数据编辑已在设置中关闭"; return false; }
    const fs::path file = pathFromUtf8(path);
    std::error_code ec;
    if (!fs::is_regular_file(file, ec)) { code = "FILE_NOT_FOUND"; error = "GGUF 文件不存在"; return false; }
    const GgufInfo before = GgufReader::read(file, false);
    if (!before.valid) { code = "GGUF_INVALID"; error = "GGUF 结构无效，拒绝写入"; return false; }
    if (!before.metadata.contains(key)) { code = "KEY_NOT_FOUND"; error = "元数据字段不存在: " + key; return false; }
    const json oldValue = before.metadata[key];

    fs::path ggufPy = s.ggufPythonPath.empty() ? fs::path() : pathFromUtf8(s.ggufPythonPath);
    if (ggufPy.empty() && !s.convertScript.empty()) {
        ggufPy = pathFromUtf8(s.convertScript).parent_path() / "gguf-py";
    }
    const fs::path script = ggufPy / "gguf" / "scripts" / "gguf_set_metadata.py";
    if (!fs::is_regular_file(script, ec)) {
        code = "GGUF_TOOL_MISSING";
        error = "未找到 gguf_set_metadata.py，请检查 gguf-py 路径：" + pathToUtf8(ggufPy);
        return false;
    }
    const std::string python = s.pythonPath.empty() ? "python" : s.pythonPath;

    std::vector<std::string> lines;
    ProcessOptions options;
    options.executable = python;
    options.args = {pathToUtf8(script), pathToUtf8(file), key, value, "--force"};
    if (dryRun) options.args.push_back("--dry-run");
    options.environment["PYTHONPATH"] = pathToUtf8(ggufPy);
    options.timeoutMs = 120000;
    options.onLine = [&](const std::string& line, bool) { if (lines.size() < 200) lines.push_back(line); };
    const ProcessResult run = ProcessRunner::run(options);
    if (!run.started || run.exitCode != 0) {
        code = "GGUF_EDIT_FAILED";
        error = "元数据写入工具失败: " + join(lines, " | ");
        return false;
    }
    if (dryRun) {
        result = json{{"dryRun", true}, {"key", key}, {"oldValue", oldValue}, {"file", pathToUtf8(file)}};
        return true;
    }

    fs::path backup;
    if (!s.ggufBackupDir.empty()) {
        fs::create_directories(pathFromUtf8(s.ggufBackupDir), ec);
        backup = pathFromUtf8(s.ggufBackupDir) / (file.filename().u8string() + ".bak-" + std::to_string(nowMs()));
    } else {
        backup = file;
        backup += ".bak-" + std::to_string(nowMs());
    }
    fs::copy_file(file, backup, fs::copy_options::overwrite_existing, ec);
    if (ec) { code = "BACKUP_FAILED"; error = "无法创建备份: " + ec.message(); return false; }

    // Run again without --dry-run (the dry-run above validated key/type/value).
    ProcessOptions write = options;
    write.args = {pathToUtf8(script), pathToUtf8(file), key, value, "--force"};
    lines.clear();
    const ProcessResult wrote = ProcessRunner::run(write);
    const GgufInfo after = GgufReader::read(file, false);
    bool same = false;
    if (!after.metadata.contains(key)) {
        same = false;
    } else {
        const json now = after.metadata[key];
        if (now.is_string()) same = now.get<std::string>() == value;
        else same = now.dump() == value || (now.is_number() && std::to_string(now.get<double>()) == value);
    }
    if (!wrote.started || wrote.exitCode != 0 || !after.valid || !same) {
        std::error_code restoreEc;
        fs::copy_file(backup, file, fs::copy_options::overwrite_existing, restoreEc);
        code = "GGUF_VERIFY_FAILED";
        error = "写入后校验失败，已回滚到备份";
        return false;
    }
    result = json{{"file", pathToUtf8(file)}, {"key", key}, {"oldValue", oldValue},
                  {"newValue", after.metadata[key]}, {"backup", pathToUtf8(backup)},
                  {"sha256", sha256File(file)}, {"size", fs::file_size(file, ec)}};
    events_.publish(json{{"type", "gguf.metadata_edited"}, {"file", pathToUtf8(file)}, {"key", key}});
    return true;
}

bool OperationsService::rollbackGgufMetadata(const std::string& path, const std::string& backupPath,
                                             json& result, std::string& error) {
    const fs::path file = pathFromUtf8(path);
    const fs::path backup = pathFromUtf8(backupPath);
    std::error_code ec;
    if (!fs::is_regular_file(backup, ec)) { error = "备份文件不存在"; return false; }
    fs::copy_file(backup, file, fs::copy_options::overwrite_existing, ec);
    if (ec) { error = "回滚失败: " + ec.message(); return false; }
    const GgufInfo info = GgufReader::read(file, false);
    if (!info.valid) { error = "回滚后 GGUF 结构无效"; return false; }
    result = json{{"file", pathToUtf8(file)}, {"backup", backupPath}, {"sha256", sha256File(file)}};
    return true;
}

// ---------------------------------------------------------------- storage
json OperationsService::storageAnalysis(bool fullHash, int maxFiles) {
    const AppSettings s = settings_.get();
    const int limit = maxFiles > 0 ? std::min(maxFiles, s.storageMaxFiles) : s.storageMaxFiles;
    const uint64_t minBytes = static_cast<uint64_t>(s.duplicateMinSizeMb) * 1024ull * 1024ull;
    struct FileInfo { std::string path; uint64_t size; std::string hash; };
    std::vector<FileInfo> files;
    json rootsReport = json::array();
    int visited = 0;
    for (const auto& root : storageRoots()) {
        std::error_code ec;
        if (!fs::is_directory(root, ec)) continue;
        uint64_t bytes = 0;
        int count = 0;
        for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec);
             it != fs::recursive_directory_iterator() && visited < limit; it.increment(ec)) {
            if (ec) break;
            if (!it->is_regular_file(ec)) continue;
            const uint64_t size = it->file_size(ec);
            ++visited; ++count; bytes += size;
            if (size < minBytes) continue;
            files.push_back({pathToUtf8(it->path()), size, ""});
        }
        rootsReport.push_back(json{{"path", pathToUtf8(root)}, {"files", count}, {"bytes", bytes}});
    }
    std::map<uint64_t, std::vector<size_t>> bySize;
    for (size_t i = 0; i < files.size(); ++i) bySize[files[i].size].push_back(i);
    json groups = json::array();
    uint64_t reclaimable = 0;
    for (const auto& entry : bySize) {
        if (entry.second.size() < 2) continue;
        std::map<std::string, std::vector<std::string>> byHash;
        for (const size_t index : entry.second) {
            std::string hash;
            if (fullHash) hash = sha256File(pathFromUtf8(files[index].path));
            else hash = quickFingerprint(pathFromUtf8(files[index].path));
            if (hash.empty()) continue;
            byHash[hash].push_back(files[index].path);
        }
        for (const auto& hashGroup : byHash) {
            if (hashGroup.second.size() < 2) continue;
            const uint64_t wasted = entry.first * (hashGroup.second.size() - 1);
            reclaimable += wasted;
            groups.push_back(json{{"size", entry.first}, {"hash", hashGroup.first},
                                  {"paths", hashGroup.second}, {"wastedBytes", wasted}});
        }
    }
    json orphans = json::array();
    const auto known = db_.query("SELECT path FROM model_versions UNION SELECT output_path FROM conversion_tasks WHERE output_path IS NOT NULL");
    std::set<std::string> knownPaths;
    for (const auto& row : known) knownPaths.insert(toLower(pathToUtf8(fs::absolute(pathFromUtf8(row.value("path", ""))))));
    for (const auto& file : files) {
        if (file.path.size() < 5) continue;
        std::string lower = toLower(file.path);
        if (lower.size() > 5 && lower.substr(lower.size() - 5) == ".gguf") {
            if (!knownPaths.count(lower)) orphans.push_back(json{{"path", file.path}, {"size", file.size}});
        }
    }
    return json{{"checkedAt", isoNow()}, {"mode", fullHash ? "full" : "quick"},
                {"scannedFiles", visited}, {"minSizeBytes", minBytes}, {"roots", rootsReport},
                {"duplicateGroups", groups}, {"reclaimableBytes", reclaimable},
                {"orphanGguf", orphans}, {"truncated", visited >= limit}};
}

} // namespace mf
