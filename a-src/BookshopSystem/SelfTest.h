#pragma once

#include "Database.h"

/* 连接与参数绑定的自检，不修改数据；入口：BookshopSystem.exe --selftest */
int runSelfTest(Database& db);
