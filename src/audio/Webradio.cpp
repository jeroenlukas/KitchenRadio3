#include "../configuration/Config.h"
#include "../information/Information.h"

#include <Arduino.h>
#include <AudioTools.h>
#include <AudioTools/AudioLibs/VS1053Stream.h>
#include <AudioTools/Communication/AudioHttp.h>

#include "cbuf_ps.h"
#include "Audioplayer.h"

#include "../system/Logger.h"
#include "../system/Stations.h"
#include "../hmi/Display.h"

// NOTE: do not use https urls! This will cause problems when reconnecting.
// Examples:
// http://icecast.omroep.nl/radio1-bb-mp3
// http://22333.live.streamtheworld.com/KINK_DISTORTION.mp3 <- does not show title in metadata
// http://22723.live.streamtheworld.com/KINK_DISTORTION_SC <- does show full metadata!

// https://github.com/andyvans/ultimate-radio/blob/main/src/AudioOut.cpp
//https://github.com/clogboy/EspWebradioPlayer/blob/main/AudioModule.cpp
//https://github.com/PeterDHabermehl/ESP32_bt_mono_speaker/blob/main/AudioTools_MonoSpeaker_rev2_fork.ino

ICYStream streamUrl(DEFAULT_BUFFER_SIZE); 

// Circular buffer for the radio stream. Will be resized later!
cbuf_ps circBuffer(1024); 

String gUrl;

bool docopy = false;

void webradio_metadata_cb(MetaDataType type, const char* str, int len);
void webradio_handle();
bool webradio_connect(int station_idx);

void webradio_url_set(String urlNew)
{
    LOGG_DEBUG("Setting URL to " + urlNew);
    gUrl = urlNew;
}

void webradio_init()
{
    // Resize circular buffer
    circBuffer.resize(CONF_WEBRADIO_BUFFERSIZE);

    // Setup callback
    streamUrl.setMetadataCallback(webradio_metadata_cb);    
}

void webradio_calculatebufferpct()
{
  information.webRadio.bufferPercentage = constrain(((double)circBuffer.available() / (double)CONF_WEBRADIO_MIN_BYTES) * 100, 0, 100);
}

void webradio_handle()
{
    if(information.audioPlayer.soundMode != WEBRADIO)
        return;
    
    // We implement our own copying function to have more control over the buffering
    uint8_t buffin[CONF_WEBRADIO_BYTESTOGET];
    uint8_t buffout[1024];
    size_t read = 0;    

    if(circBuffer.room() > CONF_WEBRADIO_BYTESTOGET)
    {
      read = streamUrl.readBytes(buffin, min(CONF_WEBRADIO_BYTESTOGET, streamUrl.available()));
      if(read > 0)
      {
        circBuffer.write(buffin, read);

        if((circBuffer.available() > CONF_WEBRADIO_MIN_BYTES) && !docopy)
        {
          LOGG_DEBUG("Buffer pre-fill complete");
          docopy = true;
        }
      }
    }   
    else LOGG_WARNING("No more room in buffer: " + String(circBuffer.available()));

    // Copy from circular buffer to output, when the buffer is full enough
    if(docopy)
    {        
        size_t readout = circBuffer.read(buffout, 100);
        vs1053.write(buffout, readout);
    }

    // If buffer runs empty, disable docopy temporarily to refill the circ buffer
    if(docopy && circBuffer.available() < CONF_WEBRADIO_MIN_BYTES_HALT)
    {
      LOGG_ERROR("Buffer underrun!");
      
      information.webRadio.cntUnderruns++;
      docopy = false;
      
      // Reconnect
      webradio_connect(information.webRadio.station_index);
    }

    information.webRadio.bytesAvailable = circBuffer.available();
}

// Connect to a radio stream
bool webradio_connect(int station_idx)
{
  information.webRadio.station_index = station_idx;
  information.webRadio.station_index_select = station_idx;

  LOGG_INFO("CONNECT: " + stations[station_idx].name);

  circBuffer.flush();
  
  if(streamUrl.begin(stations[station_idx].url.c_str(),"audio/mp3"))
  {
      LOGG_INFO("OK");        

      // Set the station name as metadata title. If the station does not provide metadata (yet), at least something is shown about the station.
      information.webRadio.metadataName = stations[station_idx].name;
      info_update_audiotitle();
      
      return true;      
  }

  LOGG_ERROR("FAIL");
  return false;
}

// Stop the current radio stream
void webradio_disconnect()
{
    LOGG_INFO("Disconnect the stream");
    if(information.audioPlayer.soundMode == WEBRADIO)
    {
        LOGG_DEBUG("Flushing buffers...");
            
        docopy = false;  
        streamUrl.end();  
        circBuffer.flush();
        vs1053.flush();

        LOGG_DEBUG("Done");        

        // Clear the metadata
        information.webRadio.metadataName = "";
        information.webRadio.metadataTitle = "";
        info_update_audiotitle();
    }
}

// Callback for Icecast metadata
void webradio_metadata_cb(MetaDataType type, const char* str, int len)
{
  LOGG_INFO("Metadata received: " + String(toStr(type)) + " => " + String(str));
  
  if(type == Title)
    information.webRadio.metadataTitle = String(str);
  else if(type == Name)
    information.webRadio.metadataName = String(str);

  // Title info changed, so reset the scrolling
  display_reset_scroll();

  info_update_audiotitle();
}