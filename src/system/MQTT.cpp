#include "../configuration/Config.h"
#include "../information/Information.h"

#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>

#include "../../version.h"

#include "Settings.h"
#include "Logger.h"

#include "../audio/Audioplayer.h"

WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);

void mqtt_publish(String topic, String payload);

bool discovery_published = false;

void mqtt_publish_discovery()
{    
    String topic_discovery = "homeassistant/device/" + settings.deviceName + "/config";
    
    JsonDocument doc;
    String payload_discovery;

    // Base device info
    doc["dev"]["ids"][0] = settings.deviceName;
    doc["dev"]["name"] = settings.deviceName;
    doc["dev"]["mf"] = "Jeroen Lukas";
    doc["dev"]["mdl"] = "KitchenRadio v3";
    doc["dev"]["configuration_url"] = "http://"  + information.system.ipAddress;
    doc["dev"]["sw_version"] = KR_VERSION;
    doc["o"]["name"] = "MQTT";
    doc["state_topic"] = settings.deviceName + "/state";

    // ESP core temp sensor
    doc["components"]["temperature"]["p"] = "sensor";
    doc["components"]["temperature"]["unique_id"] = settings.deviceName + "_core_temperature";
    doc["components"]["temperature"]["name"] = "ESP Core Temperature";
    doc["components"]["temperature"]["device_class"] = "temperature";
    doc["components"]["temperature"]["state_class"] = "measurement";
    doc["components"]["temperature"]["unit_of_measurement"] = "°C";
    doc["components"]["temperature"]["value_template"] = "{{ value_json.temperature }}";

    // Ambient light sensor
    doc["components"]["ambient_light"]["p"] = "sensor";    
    doc["components"]["ambient_light"]["unique_id"] = settings.deviceName + "_ambient_light";
    doc["components"]["ambient_light"]["name"] = "Ambient light";    
    doc["components"]["ambient_light"]["state_class"] = "measurement";
    doc["components"]["ambient_light"]["unit_of_measurement"] = "%";
    doc["components"]["ambient_light"]["value_template"] = "{{ value_json.ambient_light }}";

    // Volume control
    doc["components"]["volume"]["p"] = "number";
    doc["components"]["volume"]["unique_id"] = settings.deviceName + "_volume";
    doc["components"]["volume"]["name"] = "Volume";
    doc["components"]["volume"]["unit_of_measurement"] = "%";
    doc["components"]["volume"]["command_topic"] = settings.deviceName + "/volume/set";
    doc["components"]["volume"]["state_topic"] = settings.deviceName + "/volume/state";
    doc["components"]["volume"]["mode"] = "slider";
    doc["components"]["volume"]["min"] = 0;
    doc["components"]["volume"]["max"] = 100;

    // Audio mode control
    doc["components"]["soundmode"]["p"] = "select";
    doc["components"]["soundmode"]["unique_id"] = settings.deviceName + "_soundmode";
    doc["components"]["soundmode"]["name"] = "Sound mode";
    doc["components"]["soundmode"]["command_topic"] = settings.deviceName + "/soundmode/set";
    doc["components"]["soundmode"]["state_topic"] = settings.deviceName + "/soundmode/state";
    doc["components"]["soundmode"]["options"][0] = "Off";
    doc["components"]["soundmode"]["options"][1] = "Webradio";
    doc["components"]["soundmode"]["options"][2] = "Bluetooth";

    // Audio title
    doc["components"]["audiotitle"]["p"] = "sensor";    
    doc["components"]["audiotitle"]["unique_id"] = settings.deviceName + "_audiotitle";
    doc["components"]["audiotitle"]["name"] = "Audio title";    
    doc["components"]["audiotitle"]["state_topic"] = settings.deviceName + "/audiotitle/state";
    //doc["components"]["audiotitle"]["device_class"] = null;
    

    serializeJson(doc, payload_discovery);

    LOGG_DEBUG("Send discovery: " + payload_discovery + " to "  + topic_discovery);
    discovery_published = mqttClient.publish(topic_discovery.c_str(), payload_discovery.c_str());
}

void mqtt_publish_information()
{
    // TODO convert this to arduinojson
    String topic = settings.deviceName + "/state"; 

    String payload;

    JsonDocument doc;

    doc["temperature"] = String(information.system.coreTemperature);
    doc["ambient_light"] = String(information.system.ldr);
    //doc["audiotitle"] = String("HAllo tetst");

    serializeJson(doc, payload);

    LOGG_DEBUG("Publish info: " + payload + " to " + topic);
    mqttClient.publish(topic.c_str(), payload.c_str());

    //mqtt_publish(settings.deviceName + "/audiotitle/state", "sdfpsodfsdsfd poep");
}

void mqtt_receive_cb(char* topic_c, uint8_t* payload_c, size_t plength) 
{
    String topic = String(topic_c);
    String payload = String(payload_c, plength);
    LOGG_DEBUG("Message arrived - topic: [" + topic + "] Payload: [" + payload + "]");

    if(topic == settings.deviceName + "/volume/set")
        audioplayer_volume_set(payload.toInt());

    else if(topic == settings.deviceName + "/soundmode/set")
    {
        if(payload == "Webradio")    
            audioplayer_mode_set(WEBRADIO);
        else if(payload == "Bluetooth")
            audioplayer_mode_set(BLUETOOTH);
        else audioplayer_mode_set(OFF);
    }
}

void mqtt_publish(String topic, String payload)
{
    LOGG_DEBUG("Publish: " + payload + " to " + topic);
    
    mqttClient.publish(topic.c_str(),  payload.c_str());
}

void mqtt_reconnect() 
{
    // Loop until we're reconnected
    LOGG_INFO("Mqtt (re)connect");

    if(!mqttClient.connected()) 
    {
        LOGG_DEBUG("Attempting MQTT connection...");
               
        if (mqttClient.connect(settings.deviceName.c_str(), settings.secrets.mqtt_user.c_str(), settings.secrets.mqtt_password.c_str())) 
        {
            LOGG_DEBUG("Connected");
            
            // Subscribe to the relevant topics
            mqttClient.subscribe(String(settings.deviceName + "/volume/set").c_str());
            mqttClient.subscribe(String(settings.deviceName + "/soundmode/set").c_str());

            // Send discovery
            if(!discovery_published) 
                mqtt_publish_discovery();

            // Publish info
            mqtt_publish_information();
        } 
        else 
        {
            LOGG_ERROR("Failed, rc=" + String(mqttClient.state()));
        }
    }
}

void mqtt_begin()
{
    mqttClient.setServer(settings.secrets.mqtt_server.c_str(), 1883);
    mqttClient.setCallback(mqtt_receive_cb);    
}

void mqtt_handle()
{
    if(!mqttClient.connected())
        mqtt_reconnect();

    mqttClient.loop();
}