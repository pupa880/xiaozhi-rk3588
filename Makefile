BUILD_DIR = build
APP_DIR = app

control_center_depend := control_center.o websocket_client.o ipc_udp.o http.o uuid.o mcp_server.o xiaozhi_mqtt.o
control_center_depend := $(addprefix $(BUILD_DIR)/, $(control_center_depend))

sound_app_depend := sound_app.o aplay.o record.o opus.o ipc_udp.o
sound_app_depend := $(addprefix $(BUILD_DIR)/, $(sound_app_depend))

all: $(APP_DIR)/control_center.app $(APP_DIR)/sound_app.app  

$(APP_DIR)/control_center.app: $(control_center_depend)
	@mkdir -p $(APP_DIR)
	${CROSS_COMPILE}g++ -o $@ $^ -L/usr/local/lib/ -I/usr/local/include/mqtt -lpaho-mqttpp3 -lpaho-mqtt3a -lboost_system -lssl -lcrypto -lpthread -lcurl -lasound -std=c++17

$(APP_DIR)/sound_app.app: $(sound_app_depend)
	@mkdir -p $(APP_DIR)
	${CROSS_COMPILE}g++ -o $@ $^ -lasound -pthread -lopus -lspeexdsp -std=c++17

# 遍历 control_center 和 sound_app 目录下的所有 c 和 cpp 文件并编译成对应的 o 文件
$(BUILD_DIR)/%.o: control_center/%.cpp
	@mkdir -p $(BUILD_DIR)
	${CROSS_COMPILE}g++ -I ./ -I common/ -Wp,-MD,$@.d -g -c -o $@  $< -std=c++17
$(BUILD_DIR)/%.o: sound_app/%.cpp
	@mkdir -p $(BUILD_DIR)
	${CROSS_COMPILE}g++ -I ./ -I common/ -Wp,-MD,$@.d -g -c -o $@  $< -std=c++17

$(BUILD_DIR)/%.o: control_center/%.c
	@mkdir -p $(BUILD_DIR)
	${CROSS_COMPILE}gcc -I ./ -I common/ -Wp,-MD,$@.d -g -c -o $@  $< 
$(BUILD_DIR)/%.o: sound_app/%.c
	@mkdir -p $(BUILD_DIR)
	${CROSS_COMPILE}gcc -I ./ -I common/ -Wp,-MD,$@.d -g -c -o $@  $<

$(BUILD_DIR)/%.o: common/%.cpp
	@mkdir -p $(BUILD_DIR)
	${CROSS_COMPILE}gcc -I ./ -I common/ -Wp,-MD,$@.d -g -c -o $@  $< -std=c++17
$(BUILD_DIR)/%.o: common/%.c
	@mkdir -p $(BUILD_DIR)
	${CROSS_COMPILE}gcc -I ./ -I common/ -Wp,-MD,$@.d -g -c -o $@  $<

clean:
	rm $(BUILD_DIR)/* $(APP_DIR)/*.app
