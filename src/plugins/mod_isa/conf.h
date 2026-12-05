#ifndef _CONF_H_
#define _CONF_H_

#define PLG_ID              0x4D4F4458      // 'MODX', FalcAMP plugin id
#define PLG_VERSION         0x0103          // 0xMMmm
#define PLG_VERSION_STR     "1.03"
#define PLG_AUTHOR          "Anders Granlund"
#define PLG_REPLAY          "OpenCP"
#define PLG_REPLAY_AUTHOR   "OpenCP Team"
#define PLG_REPLAY_VERSION  "2.6.0pre6"
#define PLG_EXTENSIONS      { "MOD", "ProTracker" }, { "XM", "FastTrackerII" }, { "S3M", "ScreamTracker" }, { "IT", "ImpulseTracker" }

#define PLG_HEAP_CHUNK      (256 * 1024UL)

#endif // _CONF_H_
