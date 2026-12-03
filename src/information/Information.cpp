#include <Arduino.h>

#include "Information.h"
#include "../system/Logger.h"
#include "../system/MQTT.h"
#include "../system/Settings.h"

Information_t information;

// Should be called after bluetooth metadata or connection changes, or when web radio metadata is received
void info_update_audiotitle()
{
    //information.audioPlayer.title = title;

    

    // update...
    switch(information.audioPlayer.soundMode)
    {
        case OFF:
            information.audioPlayer.title = "";
            break;
        case WEBRADIO:
            if (information.webRadio.metadataTitle != "")
                information.audioPlayer.title = information.webRadio.metadataName + " | " + information.webRadio.metadataTitle;
            else
                information.audioPlayer.title = information.webRadio.metadataName;
            break;
        case BLUETOOTH:
            if ((information.audioPlayer.bluetoothMode == BT_PLAYING) || (information.audioPlayer.bluetoothMode == BT_PAUSED) && (information.audioPlayer.bluetoothArtist != ""))
                information.audioPlayer.title = information.audioPlayer.bluetoothArtist + " - " + information.audioPlayer.bluetoothTitle;
            else
                information.audioPlayer.title = information.audioPlayer.bluetoothConnectionStateStr;
            break;

        case TESTTONE:
            information.audioPlayer.title = "Testtone";
            break;

        default:
            information.audioPlayer.title = "??";
            break;
    }

    LOGG_DEBUG("Updated audio title to " + information.audioPlayer.title);

    mqtt_publish(settings.deviceName + "/audiotitle/state", information.audioPlayer.title);
}