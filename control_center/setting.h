#ifndef __SETTING_H__
#define __SETTING_H__

#include <string>
#include <fkYAML/node.hpp>
#include <iostream>
#include <fstream>
#include <alsa/asoundlib.h>
#include <string>

struct audio_config {
    struct{
        std::string card = "";
        std::string selem_name = "PCM";
        std::string device = "";
        int volume = 50;
        int sample_rate = 16000;
        int channels = 1;
        snd_pcm_format_t format;
    } play;
    struct{
        std::string card = "";
        std::string device = "";
        int sample_rate = 16000;
        int channels = 1;
        snd_pcm_format_t format;
    } record;
};
struct board_config {
    std::string name = "";
    std::string version = "";
};



// 这个类保存了全局的配置信息
class Setting {

private:
    Setting(){
        // 从setting.yaml文件中读取配置信息
        std::ifstream file("setting.yaml");
        if (!file.is_open()) {
            std::cerr << "Failed to open setting.yaml file" << std::endl;
            return;
        }
        fkyaml::node config = fkyaml::node::deserialize(file);
        file.close();
        
        if (config.contains("websocket_token")) {
            _websocket_token = config["websocket_token"].as_str();
        }
        if (config.contains("ota_url")) {
            _ota_url = config["ota_url"].as_str();
        }
        if (config.contains("audio")) {
            _audio.play.card = config["audio"]["play"]["card"].as_str();
            _audio.play.selem_name = config["audio"]["play"]["selem_name"].as_str();
            _audio.play.device = config["audio"]["play"]["device"].as_str();
            _audio.play.volume = config["audio"]["play"]["volume"].as_int();
            _audio.play.sample_rate = config["audio"]["play"]["sample_rate"].as_int();
            _audio.play.channels = config["audio"]["play"]["channels"].as_int();
            std::string format = config["audio"]["play"]["format"].as_str();
            if(format == "S16_LE"){
                _audio.play.format = SND_PCM_FORMAT_S16_LE;
            }

            _audio.record.card = config["audio"]["record"]["card"].as_str();
            _audio.record.device = config["audio"]["record"]["device"].as_str();
            _audio.record.sample_rate = config["audio"]["record"]["sample_rate"].as_int();
            _audio.record.channels = config["audio"]["record"]["channels"].as_int();
            format = config["audio"]["record"]["format"].as_str();
            if(format == "S16_LE"){
                _audio.record.format = SND_PCM_FORMAT_S16_LE;
            }
        }
        if (config.contains("board")) {
            _board.name = config["board"]["name"].as_str();
            _board.version = config["board"]["version"].as_str();
        }
    };
    ~Setting() = default;
    struct audio_config _audio;
    struct board_config _board;
    std::string _websocket_token = "";
    std::string _ota_url = "";

public:
    static Setting& getInstance() {
        static Setting instance;
        return instance;
    }

    // 禁用拷贝构造函数和赋值运算符
    Setting(const Setting&) = delete;
    Setting& operator=(const Setting&) = delete;

    std::string websocket_url; 
    std::string session_id;
    struct audio_config getAudioConfig() {return _audio;};
    struct board_config getBoardConfig() {return _board;};
    std::string getWebsocketToken() {return _websocket_token;};
    std::string getOtaUrl() {return _ota_url;};
};

#endif
