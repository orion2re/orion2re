#pragma once

#include <stddef.h>
#include <stdint.h>

#include <string>
#include <vector>

struct s_vfs_file;
struct s_vfs_mount_transaction;

namespace vfs {
    int8_t Init(const char* base_path);
    bool Check_Resources(const char* resources_path);
    // resources_path names data/ itself. Raw game paths cannot supply configs.
    int8_t Init_Directories(const char* resources_path, const char* game_path,
        const char* writable_path);
    void Shutdown();
    int8_t Set_Raw_Fallback_Path(const char* path);
    int8_t Set_User_Config_Path(const char* path);
    int8_t Set_User_Mods_Path(const char* path);
    // Original-file search directories, after the base and before the CD path.
    int8_t Add_Raw_Search_Path(const char* path);
    std::vector<std::string> Get_Data_Search_Paths();
    std::vector<std::string> List_Installed_Package_Ids();

    s_vfs_mount_transaction* Begin_Mount_Transaction();
    int8_t Stage_Package_Mount(s_vfs_mount_transaction* transaction,
        const char* package_id,
        std::string* diagnostic);
    bool Read_Installed_Package_Manifest(s_vfs_mount_transaction* transaction,
        const std::string& package_id, size_t max_size, std::string* source);
    int8_t Order_Package_Mounts(s_vfs_mount_transaction* transaction,
        const std::vector<std::string>& package_ids,
        std::string* diagnostic);
    bool Can_Commit_Mount_Transaction(
        const s_vfs_mount_transaction* transaction);
    bool Begin_Mount_Transaction_Commit(
        s_vfs_mount_transaction* transaction);
    void Rollback_Mount_Transaction_Commit(
        s_vfs_mount_transaction* transaction);
    void Finalize_Mount_Transaction_Commit(
        s_vfs_mount_transaction* transaction);
    int8_t Commit_Mount_Transaction(s_vfs_mount_transaction* transaction);
    void Discard_Mount_Transaction(s_vfs_mount_transaction* transaction);

    enum e_vfs_missing_policy {
        VFS_WARN_IF_MISSING,
        VFS_ALLOW_MISSING,
    };

    // Optional probes do not log or consume missing-file diagnostics.
    s_vfs_file* fopen(const char* path, const char* mode, e_vfs_missing_policy missing_policy = VFS_WARN_IF_MISSING);
    enum e_config_layer {
        CONFIG_LAYER_DATA,
        CONFIG_LAYER_WRITABLE,
    };
    // Open a loose startup config from just the selected layer. Distinguish a
    // missing optional file from one that exists but cannot be opened.
    s_vfs_file* Open_Config_Layer(e_config_layer layer, const char* path, bool* exists);
    s_vfs_file* fopen_lbx(const char* lbx_name, int32_t entry_idx);
    bool Is_Original_Lbx_Entry(const s_vfs_file* file);

    // Start cursor at zero; close each returned file. Do not change mounts while
    // iterating matching read-only files from highest to lowest priority.
    s_vfs_file* fopen_next_read(const char* path, size_t* cursor);

    // Compare files opened from the same current mount view. Equal layers tie.
    bool File_Has_Higher_Priority(const s_vfs_file* file, const s_vfs_file* other);

    size_t fread(void* ptr, size_t size, size_t count, s_vfs_file* file);
    int32_t fsize(s_vfs_file* file);
    int32_t fseek(s_vfs_file* file, int32_t offset, int32_t origin);
    int32_t ftell(s_vfs_file* file);
    int32_t fclose(s_vfs_file* file);

    int8_t Canonicalize_Asset_Path(const char* path, char* canonical_path, size_t canonical_path_size);
    int8_t Resolve_Read_Path_No_Zip(const char* path, char* resolved_path, size_t resolved_path_size);
    int8_t File_Exists(const char* path);
    bool Get_Package_Source_Stamp(const char* package_id, std::string* stamp);
} // namespace vfs