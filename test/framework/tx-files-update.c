/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * File Name     : tx-files-update.c
 * File Authors  : @Mikachu2333
 * Contributors  : @ccmywish
 *               |
 * Created On    : <2026-11-12>
 * Last Modified : <2026-12-07>
 *
 * 事务性文件批量更新测试，只测底层的字节更新与回滚机制，不依赖具体配置格式。
 * ------------------------------------------------------------*/

#define Chsrc_Version "chsrc-tx-files-update-tester"
#define CHSRC_TESTING

#include "../src/framework/base.c"
#include "../src/framework/OS.c"

/* 只在本测试的指定目标上模拟删除失败，临时文件仍按正常流程清理。 */
static bool Test_Fail_Target_Delete = false;
static char *Test_Last_Error = NULL;

static void
capture_transaction_error (const char *message)
{
  free (Test_Last_Error);
  Test_Last_Error = xy_strdup (message);
  chsrc_error2 (message);
}

#ifdef XY_Build_For_Windows
static BOOL
test_DeleteFileW (LPCWSTR path)
{
  const wchar_t *name = wcsrchr (path, L'\\');
  if (Test_Fail_Target_Delete && name && 0 == wcscmp (name + 1, L"rollback-delete-failure"))
    {
      SetLastError (ERROR_ACCESS_DENIED);
      return FALSE;
    }
  return DeleteFileW (path);
}
#define DeleteFileW test_DeleteFileW
#else
static int
test_unlink (const char *path)
{
  const char *name = strrchr (path, '/');
  if (Test_Fail_Target_Delete && name && xy_streql (name + 1, "rollback-delete-failure"))
    {
      errno = EACCES;
      return -1;
    }
  return unlink (path);
}
#define unlink test_unlink
#endif

#undef chsrc_error2
#define chsrc_error2(message) capture_transaction_error (message)
#include "../src/framework/OS/tx-files-update.c"
#undef chsrc_error2
#define chsrc_error2(str) xy_error_brkt (App_Name, ENGLISH ? "ERROR" : "错误", str)
#ifdef XY_Build_For_Windows
#undef DeleteFileW
#else
#undef unlink
#endif

static char *Test_Root = NULL;

static char *
new_path (const char *name)
{
  return xy_path_join (Test_Root, name);
}

static void
overwrite_file_with_bytes (const char *path, const char *bytes, size_t len)
{
  FILE *fp = xy_fopen (path, "wb");
  assert (NULL != fp);
  assert (len == fwrite (bytes, 1, len, fp));
  assert (0 == fclose (fp));
}

static void
assert_file_with_bytes (const char *path, const char *expected, size_t expected_len)
{
  char *actual = NULL;
  size_t len = 0;
  assert (xy_file_read_bytes (path, &actual, &len));
  assert (expected_len == len);
  assert (0 == len || 0 == memcmp (actual, expected, len));
  assert ('\0' == actual[len]);
  free (actual);
}

static FileUpdate_Plan_t
plan_file_update (char *path, char *content, size_t len)
{
  FileUpdate_Plan_t op = {
    .display_path = path, .norm_path = path, .existed = xy_file_exist (path),
    .new_content = content, .new_len = len
  };
  if (op.existed)
    assert (xy_file_read_bytes (path, &op.old_content, &op.old_len));
  return op;
}

static void
remove_file (const char *path)
{
  assert (0 == xy_file_remove (path));
}

#ifdef XY_Build_For_Windows

static void
remove_tree_w (const wchar_t *dir)
{
  size_t dir_len = wcslen (dir);
  wchar_t *pattern = xy_malloc0 ((dir_len + 3) * sizeof (wchar_t));
  wcscpy (pattern, dir);
  size_t len = dir_len;
  if (len > 0 && L'\\' != pattern[len - 1]) pattern[len++] = L'\\';
  pattern[len++] = L'*';
  pattern[len] = L'\0';

  WIN32_FIND_DATAW data;
  HANDLE find = FindFirstFileW (pattern, &data);
  free (pattern);
  if (INVALID_HANDLE_VALUE != find)
    {
      do
        {
          if (0 == wcscmp (data.cFileName, L".") || 0 == wcscmp (data.cFileName, L"..")) continue;
          size_t name_len = wcslen (data.cFileName);
          wchar_t *child = xy_malloc0 ((dir_len + name_len + 2) * sizeof (wchar_t));
          wcscpy (child, dir);
          size_t child_len = wcslen (child);
          if (child_len > 0 && L'\\' != child[child_len - 1]) wcscat (child, L"\\");
          wcscat (child, data.cFileName);
          if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            remove_tree_w (child);
          else
            {
              if (data.dwFileAttributes & FILE_ATTRIBUTE_READONLY)
                SetFileAttributesW (child, FILE_ATTRIBUTE_NORMAL);
              DeleteFileW (child);
            }
          free (child);
        }
      while (FindNextFileW (find, &data));
      FindClose (find);
    }
  RemoveDirectoryW (dir);
}

static size_t
get_TestRootDir_entries_count (void)
{
  char *pattern = xy_path_join (Test_Root, "*");
  wchar_t *wpattern = xy_utf8_to_wstr (pattern);
  free (pattern);
  assert (NULL != wpattern);

  WIN32_FIND_DATAW data;
  HANDLE find = FindFirstFileW (wpattern, &data);
  free (wpattern);
  if (INVALID_HANDLE_VALUE == find)
    {
      assert (ERROR_FILE_NOT_FOUND == GetLastError ());
      return 0;
    }

  size_t count = 0;
  do
    {
      if (0 == wcscmp (data.cFileName, L".") || 0 == wcscmp (data.cFileName, L"..")) continue;
      /* 暂存及回滚临时文件不能在成功或已处理的失败后残留。 */
      char *name = xy_wstr_to_utf8 (data.cFileName);
      assert (NULL != name);
      assert (NULL == strstr (name, ".chsrc-"));
      free (name);
      count++;
    }
  while (FindNextFileW (find, &data));
  assert (ERROR_NO_MORE_FILES == GetLastError ());
  assert (FindClose (find));
  return count;
}

static void
cleanup_test_root (void)
{
  wchar_t *root = xy_utf8_to_wstr (Test_Root);
  assert (NULL != root);
  remove_tree_w (root);
  free (root);
}

#else

static size_t
get_TestRootDir_entries_count (void)
{
  DIR *dir = opendir (Test_Root);
  assert (NULL != dir);
  size_t count = 0;
  struct dirent *entry;
  while (NULL != (entry = readdir (dir)))
    {
      if (xy_streql (entry->d_name, ".") || xy_streql (entry->d_name, "..")) continue;
      /* 暂存及回滚临时文件不能在成功或已处理的失败后残留。 */
      assert (NULL == strstr (entry->d_name, ".chsrc-"));
      count++;
    }
  assert (0 == closedir (dir));
  return count;
}

static void
cleanup_test_root (void)
{
  /* Test_Root 由 main() 中的 chsrc_create_temp_dir() 创建；断言失败时不会走到这里，方便保留现场排查。 */
  char *cleanup = xy_strcat (3, "rm -rf -- \"", Test_Root, "\"");
  assert (0 == system (cleanup));
  free (cleanup);
}

#endif

static void
test_binary_update_and_noop (void)
{
  char old[9001], desired[9001];
  for (size_t i = 0; i < sizeof (old); i++) old[i] = desired[i] = (char) (i % 251);
  desired[8000] = '!';
  char *path = new_path ("binary config");
  overwrite_file_with_bytes (path, old, sizeof (old));
  FileUpdate_Plan_t op = plan_file_update (path, desired, sizeof (desired));
  char *err = NULL;
  assert (TxFilesUpdate_OK == chsrc_update_files_transactionally (&op, 1, &err));
  assert (NULL == err);
  assert_file_with_bytes (path, desired, sizeof (desired));
  free (op.old_content);

  op = plan_file_update (path, desired, sizeof (desired));
#ifndef XY_Build_For_Windows
  struct stat before, after;
  assert (0 == stat (path, &before));
#endif
  size_t entries = get_TestRootDir_entries_count ();
  assert (TxFilesUpdate_Unchanged == chsrc_update_files_transactionally (&op, 1, &err));
  assert (NULL == err);
  assert (entries == get_TestRootDir_entries_count ());
#ifndef XY_Build_For_Windows
  assert (0 == stat (path, &after));
  assert (before.st_ino == after.st_ino && before.st_mtime == after.st_mtime);
#endif
  assert (TxFilesUpdate_Unchanged == chsrc_update_files_transactionally (NULL, 0, &err));
  free (op.old_content);
  free (path);
}

static void
test_dry_run_has_no_side_effects (void)
{
  char *path = new_path ("dry.json");
  char *missing = new_path ("missing-parent/config.json");
  char *parent = new_path ("missing-parent");
  char original[] = "{\"registry\":\"old\"}\r\n";
  char desired[] = "{\"registry\":\"new\"}\r\n";
  overwrite_file_with_bytes (path, original, strlen (original));
  FileUpdate_Plan_t ops[] = { plan_file_update (path, desired, strlen (desired)),
                         plan_file_update (missing, desired, strlen (desired)) };
  size_t entries = get_TestRootDir_entries_count ();
  ProgMode.DryRunMode = true;
  char *err = NULL;
  assert (TxFilesUpdate_OK == chsrc_update_files_transactionally (ops, 2, &err));
  /* 立即改回非 Dry Run 模式，避免影响后续测试。 */
  ProgMode.DryRunMode = false;
  assert (NULL == err);
  assert_file_with_bytes (path, original, strlen (original));
  assert (!xy_path_exist (parent));
  assert (entries == get_TestRootDir_entries_count ());
  free (ops[0].old_content);
  free (path);
  free (missing);
  free (parent);
}

static void
test_backup_uses_literal_path (void)
{
#ifdef XY_Build_For_Windows
  char *path = new_path ("config & quoted ' name");
#else
  char *path = new_path ("config $HOME ' \" `printf injected` $(printf injected)");
#endif
  overwrite_file_with_bytes (path, "old", 3);
  FileUpdate_Plan_t op = plan_file_update (path, "new", 3);
  char *err = NULL;
  assert (TxFilesUpdate_OK == chsrc_update_files_transactionally (&op, 1, &err));
  assert (NULL == err);
  char *backup = xy_2strcat (path, ".bak");
  assert_file_with_bytes (backup, "old", 3);
  assert_file_with_bytes (path, "new", 3);
  free (backup);
  free (op.old_content);
  free (path);
}

static void
test_commit_rollback (void)
{
  char *first = new_path ("commit-first");
  char *second = new_path ("commit-second");
  overwrite_file_with_bytes (first, "first original\n", 15);
  overwrite_file_with_bytes (second, "second original\n", 16);
#ifndef XY_Build_For_Windows
  assert (0 == chmod (first, 0640));
  struct stat st;
#endif
  FileUpdate_Plan_t ops[2] = { plan_file_update (first, "new\n", 4), plan_file_update (second, "new\n", 4) };
  char *err = NULL;
  FileUpdate_Test_Fail_Commit = 1;
  assert (TxFilesUpdate_Failed == chsrc_update_files_transactionally (ops, 2, &err));
  assert (NULL != err);
  free (err);
  assert_file_with_bytes (first, "first original\n", 15);
  assert_file_with_bytes (second, "second original\n", 16);
#ifndef XY_Build_For_Windows
  assert (0 == stat (first, &st));
  assert (0640 == (st.st_mode & 0777));
#endif
  get_TestRootDir_entries_count ();

  /* 批次里新建的文件，若后续项提交失败，回滚后应被删掉 */
  remove_file (first);
  free (ops[0].old_content);
  ops[0] = plan_file_update (first, "new\n", 4);
  assert (TxFilesUpdate_Failed == chsrc_update_files_transactionally (ops, 2, &err));
  free (err);
  assert (!xy_file_exist (first));
  assert_file_with_bytes (second, "second original\n", 16);
  get_TestRootDir_entries_count ();
  FileUpdate_Test_Fail_Commit = -1;
#ifndef XY_Build_For_Windows
  mode_t old_mask = umask (0022);
#endif
  assert (TxFilesUpdate_OK == chsrc_update_files_transactionally (ops, 2, &err));
#ifndef XY_Build_For_Windows
  umask (old_mask);
  assert (0 == stat (first, &st));
  assert (0644 == (st.st_mode & 0777));
#endif
  assert (NULL == err);
  assert_file_with_bytes (first, "new\n", 4);
  assert_file_with_bytes (second, "new\n", 4);
  free (ops[0].old_content);
  free (ops[1].old_content);
  free (first);
  free (second);
}

static void
test_stale_snapshot_rejects_batch (void)
{
  char *first = new_path ("stale-first");
  char *second = new_path ("stale-second");
  overwrite_file_with_bytes (first, "old", 3);
  overwrite_file_with_bytes (second, "old", 3);
  FileUpdate_Plan_t ops[] = { plan_file_update (first, "new", 3), plan_file_update (second, "new", 3) };
  overwrite_file_with_bytes (second, "edited by user", 14);
  size_t entries = get_TestRootDir_entries_count ();
  char *err = NULL;
  assert (TxFilesUpdate_Failed == chsrc_update_files_transactionally (ops, 2, &err));
  assert (NULL != err);
  free (err);
  assert_file_with_bytes (first, "old", 3);
  assert_file_with_bytes (second, "edited by user", 14);
  assert (entries == get_TestRootDir_entries_count ());
  free (ops[0].old_content);
  free (ops[1].old_content);
  free (first);
  free (second);
}

/**
 * @brief 新建文件回滚删除失败时，应提示手动删除目标，不能把目标称为备份。
 */
static void
test_new_file_rollback_failure_message (void)
{
  char *first = new_path ("rollback-delete-failure");
  char *second = new_path ("after-delete-failure");
  char *backup = xy_2strcat (first, ".bak");
  overwrite_file_with_bytes (second, "old", 3);
  bool was_english = ProgMode.EnglishMode;
  for (int english = 0; english < 2; english++)
    {
      ProgMode.EnglishMode = english;
      FileUpdate_Plan_t ops[] = { plan_file_update (first, "new", 3),
                                 plan_file_update (second, "new", 3) };
      char *err = NULL;
      Test_Fail_Target_Delete = true;
      FileUpdate_Test_Fail_Commit = 1;
      assert (TxFilesUpdate_Failed == chsrc_update_files_transactionally (ops, 2, &err));
      Test_Fail_Target_Delete = false;
      FileUpdate_Test_Fail_Commit = -1;
      assert (NULL != err);
      assert (NULL != strstr (err, ENGLISH ? "rollback incomplete" : "回滚未完成"));
      assert (NULL != Test_Last_Error);
      assert (NULL != strstr (Test_Last_Error, ENGLISH ? "remove the newly created file manually"
                                                       : "请手动删除新建文件"));
      assert (NULL != strstr (Test_Last_Error, "rollback-delete-failure"));
      assert (NULL == strstr (Test_Last_Error, ENGLISH ? "backup" : "备份"));
      assert_file_with_bytes (first, "new", 3);
      assert_file_with_bytes (second, "old", 3);
      assert (!xy_path_exist (backup));
      get_TestRootDir_entries_count ();
      free (err);
      free (Test_Last_Error);
      Test_Last_Error = NULL;
      free (ops[1].old_content);
      remove_file (first);
    }
  ProgMode.EnglishMode = was_english;
  free (backup);
  free (first);
  free (second);
}

static void
test_duplicate_existing_targets (void)
{
  char *path = new_path ("duplicate-existing");
  overwrite_file_with_bytes (path, "old", 3);
  FileUpdate_Plan_t ops[] = { plan_file_update (path, "first", 5),
                         plan_file_update (path, "second", 6) };
  size_t entries = get_TestRootDir_entries_count ();
  char *err = NULL;
  assert (TxFilesUpdate_Failed == chsrc_update_files_transactionally (ops, 2, &err));
  assert (NULL != err);
  free (err);
  assert_file_with_bytes (path, "old", 3);
  assert (entries == get_TestRootDir_entries_count ());

  ops[1].new_content = ops[0].new_content;
  ops[1].new_len = ops[0].new_len;
  assert (TxFilesUpdate_OK == chsrc_update_files_transactionally (ops, 2, &err));
  assert (NULL == err);
  assert_file_with_bytes (path, "first", 5);
  free (ops[0].old_content);
  free (ops[1].old_content);
  free (path);
}

/**
 * @brief 先遇到硬链接再遇到重复路径时，第三项仍必须跳过提交。
 */
static void
test_duplicate_hardlink_targets (bool through_symlink)
{
  char *first = new_path (through_symlink ? "dedup-symlink-first" : "dedup-hardlink-first");
  char *second = new_path (through_symlink ? "dedup-symlink-second" : "dedup-hardlink-second");
  char *alias = NULL;
  overwrite_file_with_bytes (first, "old", 3);
#ifdef XY_Build_For_Windows
  wchar_t *wfirst = xy_utf8_to_wstr (first);
  wchar_t *wsecond = xy_utf8_to_wstr (second);
  bool linked = CreateHardLinkW (wsecond, wfirst, NULL);
  free (wfirst);
  free (wsecond);
#else
  bool linked = 0 == link (first, second);
#endif
  if (!linked)
    {
      /* 与其他硬链接测试一致，文件系统不支持时跳过。 */
      free (first);
      free (second);
      return;
    }
#ifndef XY_Build_For_Windows
  if (through_symlink)
    {
      alias = new_path ("dedup-symlink-alias");
      assert (0 == symlink (second, alias));
    }
#endif
  FileUpdate_Plan_t ops[] = {
    plan_file_update (first, "new", 3),
    plan_file_update (second, "new", 3),
    plan_file_update (alias ? alias : second, "new", 3)
  };
  char *err = NULL;
  /* 若第三项被错误地提交，故障注入会让整个事务失败。 */
  FileUpdate_Test_Fail_Commit = 2;
  assert (TxFilesUpdate_OK == chsrc_update_files_transactionally (ops, 3, &err));
  FileUpdate_Test_Fail_Commit = -1;
  assert (NULL == err);
  assert_file_with_bytes (first, "new", 3);
  assert_file_with_bytes (second, "new", 3);
#ifndef XY_Build_For_Windows
  if (alias)
    {
      struct stat st;
      assert (0 == lstat (alias, &st) && S_ISLNK (st.st_mode));
      assert_file_with_bytes (alias, "new", 3);
    }
#endif
  for (size_t i = 0; i < 3; i++) free (ops[i].old_content);
  free (alias);
  free (first);
  free (second);
}

#ifndef XY_Build_For_Windows

static void
test_symlink_and_duplicate_targets (void)
{
  char *target = new_path ("link-target");
  char *link = new_path ("config-link");
  overwrite_file_with_bytes (target, "old", 3);
  assert (0 == chmod (target, 0640));
  assert (0 == symlink (target, link));
  FileUpdate_Plan_t op = plan_file_update (link, "new", 3);
  char *err = NULL;
  assert (TxFilesUpdate_OK == chsrc_update_files_transactionally (&op, 1, &err));
  struct stat st;
  assert (0 == lstat (link, &st) && S_ISLNK (st.st_mode));
  assert (0 == stat (target, &st) && 0640 == (st.st_mode & 0777));
  assert_file_with_bytes (target, "new", 3);
  free (op.old_content);

  FileUpdate_Plan_t ops[] = { plan_file_update (link, "first", 5), plan_file_update (target, "second", 6) };
  size_t entries = get_TestRootDir_entries_count ();
  assert (TxFilesUpdate_Failed == chsrc_update_files_transactionally (ops, 2, &err));
  free (err);
  assert_file_with_bytes (target, "new", 3);
  assert (entries == get_TestRootDir_entries_count ());
  ops[1].new_content = ops[0].new_content;
  ops[1].new_len = ops[0].new_len;
  assert (TxFilesUpdate_OK == chsrc_update_files_transactionally (ops, 2, &err));
  assert (NULL == err);
  assert_file_with_bytes (target, "first", 5);
  assert (0 == lstat (link, &st) && S_ISLNK (st.st_mode));
  free (ops[0].old_content);
  free (ops[1].old_content);
  free (target);
  free (link);
}

#endif

/**
 * @brief 两个不同路径指向同一个新建文件时，内容冲突必须整批拒绝
 */
static void
test_duplicate_new_paths (void)
{
  char *missing = new_path ("duplicate-new");
  char *alias = new_path ("./duplicate-new");
  FileUpdate_Plan_t ops[] = { plan_file_update (missing, "first", 5),
                         plan_file_update (alias, "second", 6) };
  size_t entries = get_TestRootDir_entries_count ();
  char *err = NULL;
  assert (TxFilesUpdate_Failed == chsrc_update_files_transactionally (ops, 2, &err));
  free (err);
  assert (!xy_path_exist (missing));
  assert (entries == get_TestRootDir_entries_count ());
  free (missing);
  free (alias);
}

static void
test_empty_content (void)
{
  char *path = new_path ("empty-config");
  FileUpdate_Plan_t op = plan_file_update (path, NULL, 0);
  char *err = NULL;
  assert (TxFilesUpdate_Unchanged == chsrc_update_files_transactionally (&op, 1, &err));
  assert (!xy_path_exist (path));
  overwrite_file_with_bytes (path, "old", 3);
  op = plan_file_update (path, NULL, 0);
  assert (TxFilesUpdate_OK == chsrc_update_files_transactionally (&op, 1, &err));
  assert_file_with_bytes (path, "", 0);
  free (op.old_content);
  free (path);
}

#ifndef XY_Build_For_Windows

/**
 * @brief 悬空符号链接不能被跟随，也不能顺带创建其目标
 */
static void
test_dangling_symlink_target (void)
{
  char *link = new_path ("dangling-link");
  char *missing = new_path ("missing-target");
  assert (0 == symlink (missing, link));
  FileUpdate_Plan_t op = plan_file_update (link, "new", 3);
  size_t entries = get_TestRootDir_entries_count ();
  char *err = NULL;
  assert (TxFilesUpdate_Failed == chsrc_update_files_transactionally (&op, 1, &err));
  free (err);
  struct stat st;
  assert (0 == lstat (link, &st) && S_ISLNK (st.st_mode));
  assert (!xy_path_exist (missing));
  assert (entries == get_TestRootDir_entries_count ());
  free (link);
  free (missing);
}

/**
 * @brief 指向同一文件的两个硬链接路径：新内容不同时整批拒绝，
 *        新内容相同时必须分别替换两个目录项，不能合并，否则会漏改另一个路径
 */
static void
test_hardlink_targets (void)
{
  char *first = new_path ("hardlink-first");
  char *second = new_path ("hardlink-second");
  overwrite_file_with_bytes (first, "old", 3);
  if (0 != link (first, second))
    {
      /* 文件系统不支持硬链接时跳过 */
      free (first);
      free (second);
      return;
    }

  size_t entries = get_TestRootDir_entries_count ();

  FileUpdate_Plan_t conflict[] = { plan_file_update (first, "aaa", 3),
                              plan_file_update (second, "bbb", 3) };
  char *err = NULL;
  assert (TxFilesUpdate_Failed == chsrc_update_files_transactionally (conflict, 2, &err));
  assert (NULL != err);
  free (err);
  assert_file_with_bytes (first, "old", 3);
  assert (entries == get_TestRootDir_entries_count ());
  free (conflict[0].old_content);
  free (conflict[1].old_content);

  FileUpdate_Plan_t same[] = { plan_file_update (first, "new", 3),
                          plan_file_update (second, "new", 3) };
  err = NULL;
  assert (TxFilesUpdate_OK == chsrc_update_files_transactionally (same, 2, &err));
  assert (NULL == err);
  assert_file_with_bytes (first, "new", 3);
  assert_file_with_bytes (second, "new", 3);
  free (same[0].old_content);
  free (same[1].old_content);
  free (first);
  free (second);
}

/**
 * @brief 目标文件名接近 NAME_MAX 时，临时文件使用固定短名，不会因拼接原文件名而超长
 */
static void
test_long_basename_target (void)
{
  char name[251];
  memset (name, 'a', 245);
  memcpy (name + 245, ".conf", 6);

  char *path = new_path (name);
  FileUpdate_Plan_t op = plan_file_update (path, "v1", 2);
  char *err = NULL;
  assert (TxFilesUpdate_OK == chsrc_update_files_transactionally (&op, 1, &err));
  assert (NULL == err);
  assert_file_with_bytes (path, "v1", 2);

  op = plan_file_update (path, "v2", 2);
  assert (TxFilesUpdate_OK == chsrc_update_files_transactionally (&op, 1, &err));
  assert (NULL == err);
  assert_file_with_bytes (path, "v2", 2);
  free (op.old_content);
  free (path);
}

/**
 * @brief 非法的新文件名必须在创建父目录前拒绝。
 */
static void
test_invalid_new_basename (void)
{
  const char *suffixes[] = { "foo/", ".", ".." };
  for (size_t i = 0; i < sizeof suffixes / sizeof suffixes[0]; i++)
    {
      char *parent = new_path ("invalid-new-parent");
      char *path = xy_path_join (parent, suffixes[i]);
      FileUpdate_Plan_t op = plan_file_update (path, "new", 3);
      size_t entries = get_TestRootDir_entries_count ();
      char *err = NULL;
      assert (!xy_path_exist (parent));
      assert (TxFilesUpdate_Failed == chsrc_update_files_transactionally (&op, 1, &err));
      assert (NULL != err);
      assert (!xy_path_exist (parent));
      assert (entries == get_TestRootDir_entries_count ());
      free (err);
      free (path);
      free (parent);
    }
}

#endif

/**
 * @brief 创建父目录成功或目录已存在时返回 true；同名普通文件必须报错并保持原内容
 */
static void
test_create_parent_dirs_result (void)
{
  char *dir = new_path ("created-parent");
  char *path = xy_path_join (dir, "config");
  assert (chsrc_ensure_dir (dir, false));
  assert (xy_dir_exist (dir));
  assert (chsrc_ensure_dir (dir, false));
  assert (!xy_path_exist (path));
  free (path);
  free (dir);

  char *file = new_path ("occupied-parent");
  overwrite_file_with_bytes (file, "keep", 4);
  errno = 0;
  assert (!chsrc_ensure_dir (file, false));
  assert (ENOTDIR == errno);

  path = xy_path_join (file, "config");
  FileUpdate_Plan_t op = plan_file_update (path, "new", 3);
  char *err = NULL;
  assert (TxFilesUpdate_Failed == chsrc_update_files_transactionally (&op, 1, &err));
  assert (NULL != err);
  free (err);
  assert_file_with_bytes (file, "keep", 4);
  free (path);
  free (file);
}

#ifdef XY_Build_For_Windows

/**
 * @brief 同目录超过 13 个已有文件时，暂存、回滚及再次提交都应成功。
 */
static void
test_large_same_directory_batch (void)
{
  enum { count = 32 };
  FileUpdate_Plan_t ops[count];
  for (size_t i = 0; i < count; i++)
    {
      char name[32];
      snprintf (name, sizeof name, "large-batch-%zu", i);
      char *path = new_path (name);
      overwrite_file_with_bytes (path, "old", 3);
      ops[i] = plan_file_update (path, "new", 3);
    }

  char *err = NULL;
  FileUpdate_Test_Fail_Commit = count - 1;
  assert (TxFilesUpdate_Failed == chsrc_update_files_transactionally (ops, count, &err));
  FileUpdate_Test_Fail_Commit = -1;
  assert (NULL != err && NULL != strstr (err, ops[count - 1].norm_path));
  free (err);
  for (size_t i = 0; i < count; i++)
    {
      assert_file_with_bytes (ops[i].norm_path, "old", 3);
      char *backup = xy_2strcat (ops[i].norm_path, ".bak");
      assert_file_with_bytes (backup, "old", 3);
      free (backup);
    }
  get_TestRootDir_entries_count ();

  assert (TxFilesUpdate_OK == chsrc_update_files_transactionally (ops, count, &err));
  assert (NULL == err);
  for (size_t i = 0; i < count; i++)
    {
      assert_file_with_bytes (ops[i].norm_path, "new", 3);
      free (ops[i].old_content);
      free (ops[i].norm_path);
    }
  get_TestRootDir_entries_count ();
}

/**
 * @brief Windows 下目标文件带只读属性时，应在暂存阶段直接拒绝，不留备份也不修改原文件
 */
static void
test_readonly_target_rejected (void)
{
  char *path = new_path ("readonly-config");
  overwrite_file_with_bytes (path, "old", 3);
  wchar_t *wpath = xy_utf8_to_wstr (path);
  assert (NULL != wpath);
  assert (SetFileAttributesW (wpath, FILE_ATTRIBUTE_READONLY));

  FileUpdate_Plan_t op = plan_file_update (path, "new", 3);
  size_t entries = get_TestRootDir_entries_count ();
  char *err = NULL;
  assert (TxFilesUpdate_Failed == chsrc_update_files_transactionally (&op, 1, &err));
  assert (NULL != err);
  free (err);
  assert_file_with_bytes (path, "old", 3);
  assert (entries == get_TestRootDir_entries_count ());

  assert (SetFileAttributesW (wpath, FILE_ATTRIBUTE_NORMAL));
  free (wpath);
  free (op.old_content);
  free (path);
}


/**
 * @brief Windows 下文件名超长时事务失败，整批目标保持原样，暂存文件被清理。
 *
 * 不同长路径配置下，失败可能发生在暂存或提交阶段；提交前生成的用户备份允许保留。
 */
static void
test_path_limit_error (void)
{
  char *norm = xy_normalize_path ("C:/Windows/Temp");
  assert (0 == strcmp (norm, "C:\\Windows\\Temp"));
  free (norm);

  char name[301];
  memset (name, 'x', sizeof (name) - 1);
  name[sizeof (name) - 1] = '\0';
  char *first = new_path ("before-path-error");
  char *too_long = new_path (name);
  char *backup = xy_2strcat (first, ".bak");
  overwrite_file_with_bytes (first, "old", 3);
  assert (!xy_path_exist (backup));
  FileUpdate_Plan_t ops[] = {
    plan_file_update (first, "new", 3),
    { .display_path = too_long, .norm_path = too_long,
      .new_content = "new", .new_len = 3 }
  };
  size_t entries = get_TestRootDir_entries_count ();
  char *err = NULL;
  assert (TxFilesUpdate_Failed == chsrc_update_files_transactionally (ops, 2, &err));
  assert (NULL != err && NULL != strstr (err, too_long));
  assert_file_with_bytes (first, "old", 3);
  assert (!xy_path_exist (too_long));
  bool has_backup = xy_file_exist (backup);
  if (has_backup) assert_file_with_bytes (backup, "old", 3);
  /* 只允许新增该持久备份；计数函数还会检查没有 .chsrc- 临时文件残留。 */
  assert (entries + (has_backup ? 1 : 0) == get_TestRootDir_entries_count ());
  free (err);
  free (ops[0].old_content);
  free (backup);
  free (first);
  free (too_long);
}

/**
 * @brief 验证解析驱动器根目录（如 C:\）时能正确返回根目录本身，不向根目录写文件
 */
static void
test_drive_root_resolution (void)
{
  wchar_t *test_root = xy_utf8_to_wstr (Test_Root);
  wchar_t *full = txfu_to_full_path (test_root);
  free (test_root);
  assert (NULL != full);
  if (L':' == full[1])
    {
      wchar_t root[] = { full[0], L':', L'\\', L'\0' };
      wchar_t *resolved = txfu_to_final_path (root, NULL);
      assert (NULL != resolved && 0 == _wcsicmp (root, resolved));
      free (resolved);
    }
  free (full);
}

#endif

/**
 * @brief 计划为空或把目录当作目标文件时，应在写入前直接拒绝
 */
static void
test_invalid_update_plans (void)
{
  size_t entries = get_TestRootDir_entries_count ();
  char *err = NULL;
  assert (TxFilesUpdate_Failed == chsrc_update_files_transactionally (NULL, 1, &err));
  assert (NULL != err);
  free (err);
  err = NULL;
  FileUpdate_Plan_t op = { .display_path = Test_Root, .norm_path = Test_Root,
                      .existed = true, .new_content = "new", .new_len = 3 };
  assert (TxFilesUpdate_Failed == chsrc_update_files_transactionally (&op, 1, &err));
  assert (NULL != err);
  free (err);
  assert (entries == get_TestRootDir_entries_count ());
}

int
main (void)
{
  char *tmp_err = NULL;
  Test_Root = chsrc_create_temp_dir ("chsrc_tx_files_update", &tmp_err);
  assert (NULL != Test_Root && NULL == tmp_err);
#ifndef XY_Build_For_Windows
  assert (0 == setenv ("HOME", Test_Root, 1));
#endif
  xy_init ();
  setvbuf (stdout, NULL, _IOLBF, 0);
  test_binary_update_and_noop ();
  test_backup_uses_literal_path ();
  test_dry_run_has_no_side_effects ();
  test_commit_rollback ();
  test_new_file_rollback_failure_message ();
  test_stale_snapshot_rejects_batch ();
  test_duplicate_existing_targets ();
  test_duplicate_hardlink_targets (false);
#ifndef XY_Build_For_Windows
  test_symlink_and_duplicate_targets ();
  test_duplicate_hardlink_targets (true);
#endif
  test_duplicate_new_paths ();
  test_empty_content ();
  test_create_parent_dirs_result ();
#ifndef XY_Build_For_Windows
  test_dangling_symlink_target ();
  test_hardlink_targets ();
  test_long_basename_target ();
  test_invalid_new_basename ();
#endif
#ifdef XY_Build_For_Windows
  test_path_limit_error ();
  test_drive_root_resolution ();
  test_readonly_target_rejected ();
  test_large_same_directory_batch ();
#endif
  test_invalid_update_plans ();
  get_TestRootDir_entries_count ();
  cleanup_test_root ();
  free (Test_Root);
  puts ("tx-files-update: all test groups passed");
  return 0;
}
