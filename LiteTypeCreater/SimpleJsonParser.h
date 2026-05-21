#pragma once

#include <string.h>
#include <stdlib.h>

/**
 * @brief 轻量级 JSON 解析器，支持解析扁平 JSON 对象中的整数值
 *
 * 示例 JSON 格式：
 * {
 *     "xoffset": 0,
 *     "yoffset": 2,
 *     "advance": 16,
 *     "fontheight": 24
 * }
 */
class SimpleJsonParser
{
public:
    /**
     * @brief 从 JSON 字符串中获取指定键的整数值
     * @param pJson  JSON 字符串
     * @param pKey   要查找的键名
     * @param nDefault 默认值（键不存在时返回）
     * @return 键对应的整数值，或默认值
     */
    static int GetInt(const char *pJson, const char *pKey, int nDefault = 0)
    {
        if (!pJson || !pKey)
        {
            return nDefault;
        }

        const char *pPos = FindKey(pJson, pKey);
        if (!pPos)
        {
            return nDefault;
        }

        pPos = SkipColon(pPos);
        if (!pPos)
        {
            return nDefault;
        }

        return ParseIntValue(pPos, nDefault);
    }

private:
    /**
     * @brief 在 JSON 字符串中查找指定键的位置
     * @param pJson  JSON 字符串
     * @param pKey   要查找的键名
     * @return 指向键名后冒号位置的指针，未找到返回 NULL
     */
    static const char* FindKey(const char *pJson, const char *pKey)
    {
        size_t nKeyLen = strlen(pKey);
        const char *p = pJson;

        while (*p)
        {
            p = strchr(p, '"');
            if (!p)
            {
                return NULL;
            }
            p++;

            if (strncmp(p, pKey, nKeyLen) == 0 && p[nKeyLen] == '"')
            {
                return p + nKeyLen + 1;
            }
            p += nKeyLen;
        }
        return NULL;
    }

    /**
     * @brief 跳过冒号和空白字符
     * @param p 指向键名结束引号后的位置
     * @return 指向冒号后数值起始位置的指针
     */
    static const char* SkipColon(const char *p)
    {
        while (*p && *p != ':')
        {
            p++;
        }
        if (*p != ':')
        {
            return NULL;
        }
        p++;

        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
        {
            p++;
        }
        return p;
    }

    /**
     * @brief 从当前位置解析整数值
     * @param p     指向数值起始位置
     * @param nDefault 解析失败时的默认值
     * @return 解析得到的整数值
     */
    static int ParseIntValue(const char *p, int nDefault)
    {
        if (!p || !*p)
        {
            return nDefault;
        }

        int nSign = 1;
        int nResult = 0;
        bool bHasDigit = false;

        if (*p == '-')
        {
            nSign = -1;
            p++;
        }
        else if (*p == '+')
        {
            p++;
        }

        while (*p >= '0' && *p <= '9')
        {
            nResult = nResult * 10 + (*p - '0');
            p++;
            bHasDigit = true;
        }

        return bHasDigit ? nSign * nResult : nDefault;
    }
};
