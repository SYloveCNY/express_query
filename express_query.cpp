#include <iostream>
#include <string>
#include <curl/curl.h>
#include "rapidjson/document.h"
#include "rapidjson/writer.h"
#include "rapidjson/stringbuffer.h"

using namespace std;
using namespace rapidjson;

// 回调函数：将HTTP响应写入内存字符串
size_t WriteCallback(void* contents, size_t size, size_t nmemb, string* s) {
    size_t newLength = size * nmemb;
    try {
        s->append((char*)contents, newLength);
    } catch (bad_alloc& e) {
        return 0; // 内存分配失败
    }
    return newLength;
}

// 发送HTTP GET请求
string httpGet(const string& url) {
    CURL* curl = curl_easy_init();
    string response_string;

    if (curl) {
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_string);
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L); // 跟随重定向
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L); // 超时10秒

        CURLcode res = curl_easy_perform(curl);
        if (res != CURLE_OK) {
            cerr << "请求失败: " << curl_easy_strerror(res) << endl;
        }
        curl_easy_cleanup(curl);
    }
    return response_string;
}

// 解析并显示快递信息（以快递100API为例，实际需根据目标API调整字段）
void parseExpressInfo(const string& jsonStr) {
    Document doc;
    doc.Parse(jsonStr.c_str());

    if (doc.HasParseError()) {
        cerr << "JSON解析错误: " << doc.GetParseError() << endl;
        return;
    }

    // 1. 处理status字段（先判断是否为字符串，再转换为整数）
    int status = -1;
    if (doc.HasMember("status")) {
        const Value& statusVal = doc["status"];
        if (statusVal.IsString()) {
            // 字符串类型的status（如"400"），转换为整数
            try {
                status = stoi(statusVal.GetString());
            } catch (...) {
                cerr << "status字段转换失败: " << statusVal.GetString() << endl;
                return;
            }
        } else if (statusVal.IsInt()) {
            // 整数类型的status（备用逻辑）
            status = statusVal.GetInt();
        } else {
            cerr << "status字段类型错误（既不是字符串也不是整数）" << endl;
            return;
        }
    } else {
        cerr << "JSON缺少status字段" << endl;
        return;
    }

    // 2. 根据status处理结果
    if (status == 200) { // 成功状态码（以API实际定义为准）
        cout << "\n====== 快递信息 ======" << endl;
        // 解析快递公司（com字段）
        if (doc.HasMember("com") && doc["com"].IsString()) {
            cout << "快递公司: " << doc["com"].GetString() << endl;
        }
        // 解析快递单号（nu字段）
        if (doc.HasMember("nu") && doc["nu"].IsString()) {
            cout << "快递单号: " << doc["nu"].GetString() << endl;
        }
        // 解析物流状态（state字段，0=运输中，1=已签收等）
        if (doc.HasMember("state") && doc["state"].IsString()) {
            string state = doc["state"].GetString();
            cout << "物流状态: " << (state == "1" ? "已签收" : "运输中") << endl;
        }

        // 解析物流轨迹（data数组）
        if (doc.HasMember("data") && doc["data"].IsArray()) {
            cout << "\n====== 物流轨迹 ======" << endl;
            const Value& data = doc["data"];
            for (SizeType i = 0; i < data.Size(); ++i) {
                const Value& node = data[i];
                if (node.HasMember("time") && node["time"].IsString() &&
                    node.HasMember("context") && node["context"].IsString()) {
                    cout << "[" << node["time"].GetString() << "] " 
                         << node["context"].GetString() << endl;
                }
            }
        } else {
            cout << "暂无物流轨迹数据" << endl;
        }
    } else {
        // 失败状态（打印错误信息）
        if (doc.HasMember("message") && doc["message"].IsString()) {
            cerr << "\n查询失败（状态码: " << status << "）: " << doc["message"].GetString() << endl;
        } else {
            cerr << "\n查询失败，状态码: " << status << endl;
        }
    }
}

// 拼接查询URL（以快递100为例，实际需替换为目标API）
string buildUrl(const string& com, const string& num) {
    string key = "qoHxZhbg1946"; // 替换为申请的key
    return "https://poll.kuaidi100.com/query?type=" + com + "&postid=" + num + "&key=" + key;
}

// 交互式获取用户输入
void getInputFromUser(string& com, string& num) {
    cout << "请输入快递公司代号（如 'sf' 代表顺丰）: ";
    cin >> com;
    cout << "请输入快递单号: ";
    cin >> num;
}

int main(int argc, char* argv[]) {
    string com, num;

    // 从命令行参数获取或交互式输入
    if (argc == 3) {
        com = argv[1];
        num = argv[2];
    } else {
        cout << "用法: " << argv[0] << " <快递公司代号> <快递单号>\n将进入交互式输入模式...\n" << endl;
        getInputFromUser(com, num);
    }

    // 初始化libcurl
    curl_global_init(CURL_GLOBAL_DEFAULT);

    // 构建URL并发送请求
    string url = buildUrl(com, num);
    cout << "\n查询中... URL: " << url << endl;
    string response = httpGet(url);

    // 在 httpGet 之后，parseExpressInfo 之前添加：
    cout << "\nAPI原始响应: \n" << response << endl;

    if (!response.empty()) {
        parseExpressInfo(response);
    } else {
        cerr << "未获取到响应数据" << endl;
    }

    // 清理资源
    curl_global_cleanup();
    return 0;
}
