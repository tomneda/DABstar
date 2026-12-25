#pragma once

#include "glob_data_types.h"
#include <QString>

const char* getASCTy (i16 ASCTy);
const char* getDSCTy (i16 DSCTy);
const char* getAudioStandard (i16 ASCTy);
const char* getLanguage (i16 language);
const char* getCountry	(u8 ecc, u8 countryId);
//const char * getProgramType_Not_NorthAmerica(i16 programType);
const char* getProgramType (i16 programType);
const char* getProgramType_For_NorthAmerica(i16 programType);
//const char * getProgramType(bool, u8 interTabId, i16 programType);
const char* getUserApplicationType(i16 appType);
const char* getFECscheme(i16 FEC_scheme);
const char* getProtectionLevel (bool shortForm, i16 protLevel);
const char* getCodeRate (bool shortForm, i16 protLevel);
QString get_announcement_types_str(u16 iFlags); // all set announcement types, separated by comma
const char* get_user_app_type_str(i16 iAppType); // user application type of FIG 0/13, nullptr if unknown
const char* get_DSCTy_AppType(i8 iDSCTy, i16 iAppType);
