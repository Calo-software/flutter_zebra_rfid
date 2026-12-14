/******************************************************************************
 *
 *       Copyright Zebra Technologies Corporation. 2026
 *
 *       The copyright notice above does not evidence any
 *       actual or intended publication of such source code.
 *       The code contains Zebra Technologies
 *       Confidential Proprietary Information.
 *
 *
 *  Description:   ConfigurationUpdateEvent.h
 *
 *  Notes:
 *
 ******************************************************************************/

#import <Foundation/Foundation.h>
#import <ZebraScannerSDK/SbtScannerInfo.h>
#import <ZebraScannerSDK/SbtSdkDefs.h>

/// Class which wraps the configuration updating details and send these details via ``ZebraScannerSDK/ISbtSdkApiDelegate/sbtEventConfigurationUpdate:`` event
@interface ConfigurationUpdateEvent : NSObject


/// Scanner information that triggered the event
@property (nonatomic, retain) SbtScannerInfo *scannerInfo;

/// Maximum number of records contained in the configuration update file
@property(readonly) int maxRecords;

/// Record number that is being pushed in to the scanner
@property(readonly) int currentRecord;

/// Status of the configuration update event
@property(readonly) SBT_RESULT status;

/// Event type of the configuration update event
@property(readonly) SBT_CONFIG_UPDATE_EVENT eventType;



- (instancetype)initWithScannerInfo:(SbtScannerInfo*)__scannerInfo withRecords:(int)__maxRecords withCurrentRecord:(int)__currentRecord withStatus:(SBT_RESULT)__status withEventType:(SBT_CONFIG_UPDATE_EVENT)__eventType;

@end
