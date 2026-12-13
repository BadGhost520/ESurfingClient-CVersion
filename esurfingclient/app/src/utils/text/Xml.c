#include "utils/text/TextUtils.h"
#include "utils/time/TimeUtils.h"

#include "core/States.h"

#include "utils/log/Logger.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char* xml_parser(const char* xml_data, const char* tag)
{
    if (xml_data == NULL || tag == NULL) return NULL;

    char start_tag[256];
    snprintf(start_tag, sizeof(start_tag), "<%s>", tag);

    char end_tag[256];
    snprintf(end_tag, sizeof(end_tag), "</%s>", tag);

    const char* start_pos = strstr(xml_data, start_tag);
    if (!start_pos) return NULL;
    start_pos += strlen(start_tag);

    const char* end_pos = strstr(start_pos, end_tag);
    if (!end_pos) return NULL;

    const size_t content_length = end_pos - start_pos;
    if (content_length <= 0) return NULL;

    char* content = malloc(content_length + 1);
    if (!content) return NULL;

    strncpy(content, start_pos, content_length);
    content[content_length] = '\0';
    return content;
}

char* create_xml_payload(const XmlChoose choose)
{
    char cur_tm[32];
    get_fmt_time(cur_tm, CONSOLE_FORMAT);

    // 每次调用都给一块自己的缓冲: 单进程多账号时几个认证线程会同时走到这里,
    // 用静态缓冲会互相覆盖 (调用方负责 free)
    char* xml = malloc(XML_BUFFER_SIZE);
    if (xml == NULL)
    {
        LOG_ERROR("XML 缓冲区分配失败");
        return NULL;
    }

    LOG_DEBUG("XML 选择代码: %d", choose);
    int xml_len = 0;
    switch (choose)
    {
    case GET_TICKET:
        xml_len = snprintf(xml, XML_BUFFER_SIZE,
            "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
            "<request>\n"
            "    <user-agent>%s</user-agent>\n"
            "    <client-id>%s</client-id>\n"
            "    <local-time>%s</local-time>\n"
            "    <host-name>%s</host-name>\n"
            "    <ipv4>%s</ipv4>\n"
            "    <ipv6></ipv6>\n"
            "    <mac>%s</mac>\n"
            "    <ostag>%s</ostag>\n"
            "    <gwip>%s</gwip>\n"
            "</request>\n",
            safe_str(g_prog_status[tl_thread_idx].cfg.user_agent),
            safe_str(g_prog_status[tl_thread_idx].auth_cfg.client_id),
            safe_str(cur_tm),
            safe_str(g_prog_status[tl_thread_idx].auth_cfg.host_name),
            safe_str(g_prog_status[tl_thread_idx].auth_cfg.client_ip),
            safe_str(g_prog_status[tl_thread_idx].auth_cfg.mac_addr),
            safe_str(g_prog_status[tl_thread_idx].auth_cfg.ostag),
            safe_str(g_prog_status[tl_thread_idx].auth_cfg.gwip)
        );
        break;
    case LOGIN:
        xml_len = snprintf(xml, XML_BUFFER_SIZE,
            "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
            "<request>\n"
            "    <user-agent>%s</user-agent>\n"
            "    <client-id>%s</client-id>\n"
            "    <ticket>%s</ticket>\n"
            "    <local-time>%s</local-time>\n"
            "    <userid>%s</userid>\n"
            "    <passwd>%s</passwd>\n"
            "</request>\n",
            safe_str(g_prog_status[tl_thread_idx].cfg.user_agent),
            safe_str(g_prog_status[tl_thread_idx].auth_cfg.client_id),
            safe_str(g_prog_status[tl_thread_idx].auth_cfg.ticket),
            safe_str(cur_tm),
            safe_str(g_prog_status[tl_thread_idx].cfg.usr),
            safe_str(g_prog_status[tl_thread_idx].cfg.pwd)
        );
        break;
    case HEART_BEAT:
    case TERM:
        xml_len = snprintf(xml, XML_BUFFER_SIZE,
            "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
            "<request>\n"
            "    <user-agent>%s</user-agent>\n"
            "    <client-id>%s</client-id>\n"
            "    <local-time>%s</local-time>\n"
            "    <host-name>%s</host-name>\n"
            "    <ipv4>%s</ipv4>\n"
            "    <ticket>%s</ticket>\n"
            "    <ipv6></ipv6>\n"
            "    <mac>%s</mac>\n"
            "    <ostag>%s</ostag>\n"
            "</request>\n",
            safe_str(g_prog_status[tl_thread_idx].cfg.user_agent),
            safe_str(g_prog_status[tl_thread_idx].auth_cfg.client_id),
            safe_str(cur_tm),
            safe_str(g_prog_status[tl_thread_idx].auth_cfg.host_name),
            safe_str(g_prog_status[tl_thread_idx].auth_cfg.client_ip),
            safe_str(g_prog_status[tl_thread_idx].auth_cfg.ticket),
            safe_str(g_prog_status[tl_thread_idx].auth_cfg.mac_addr),
            safe_str(g_prog_status[tl_thread_idx].auth_cfg.ostag)
        );
        break;
    default:
        LOG_ERROR("XML 选择代码错误");
        free(xml);
        return NULL;
    }
    if (xml_len <= 0)
    {
        LOG_ERROR("XML 创建失败");
        free(xml);
        return NULL;
    }
    if (xml_len >= XML_BUFFER_SIZE)
    {
        LOG_ERROR("XML 内容过长 (需要 %zu 字节，但缓冲区只有 %d 字节)", (size_t)xml_len + 1, XML_BUFFER_SIZE);
        free(xml);
        return NULL;
    }
    LOG_DEBUG("创建 XML 完成");
    if (choose != LOGIN)
    {
        LOG_DEBUG("XML 内容为:\n%s", xml);
    }
    return xml;
}

char* extract_between_tags(const char* text, const char* start_tag, const char* end_tag)
{
    if (!text)
    {
        LOG_ERROR("传入文本为空");
        return NULL;
    }
    char* start = strstr(text, start_tag);
    if (!start)
    {
        LOG_ERROR("未找到开头标签: %s", start_tag);
        return NULL;
    }
    start += strlen(start_tag);
    char* end = strstr(start, end_tag);
    if (!end)
    {
        LOG_WARN("未找到结尾标签: %s, 返回", end_tag);
        return NULL;
    }
    const size_t len = end - start;
    if (len == 0) LOG_WARN("提取到空内容 (标签: %s...%s)", start_tag, end_tag);
    char* result = malloc(len + 1);
    if (!result)
    {
        LOG_ERROR("分配内存失败");
        return NULL;
    }
    memcpy(result, start, len);
    result[len] = '\0';
    return result;
}

char* clean_cdata(const char* text)
{
    return extract_between_tags(text, "<![CDATA[", "]]>");
}
