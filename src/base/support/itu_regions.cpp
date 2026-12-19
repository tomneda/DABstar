/*
 * Copyright (c) 2026 by Thomas Neder (https://github.com/tomneda)
 *
 * DABstar is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2 of the License, or any later version.
 *
 * DABstar is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along with DABstar. If not, write to the Free Software
 * Foundation, Inc. 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */
#include "itu_regions.h"
#include "qt_compat.h"
#include <array>
#include <unordered_map>
#include <QDebug>
#include <QRegularExpression>

using TItuMap = std::unordered_map<u16, ItuTables::SItuEntry>;

struct SRawEntry
{
  u8           ecc;
  u8           countryId;
  const char* ITU_Code;
  const char* ISO_Code; // ISO 3166-1 alpha-2 (lower case, used for the flag icon), empty if not known
  const char* Country;
};

// ITU Regions — ETSI TS 101 756 V2.4.1, clause 5.4
// NOTE: Lower case ITU codes indicate no known official ITU code (per standard note).
// Entries with duplicate keys (same ECC + Country Id) are defined that way in the standard itself;
// the first listed entry wins via map::insert semantics.
static constexpr std::array cTable3to7 =
{
  // Table 3: ITU Region 1 (European broadcasting area)
  SRawEntry{ 0xE0, 0x09, "ALB", "al", "Albania"            },
  SRawEntry{ 0xE0, 0x02, "ALG", "dz", "Algeria"            },
  SRawEntry{ 0xE0, 0x03, "AND", "ad", "Andorra"            },
  SRawEntry{ 0xE4, 0x0A, "ARM", "am", "Armenia"            },
  SRawEntry{ 0xE0, 0x0A, "AUT", "at", "Austria"            },
  SRawEntry{ 0xE3, 0x0B, "AZE", "az", "Azerbaijan"         },
  SRawEntry{ 0xE0, 0x06, "BEL", "be", "Belgium"            },
  SRawEntry{ 0xE3, 0x0F, "BLR", "by", "Belarus"            },
  SRawEntry{ 0xE4, 0x0F, "BIH", "ba", "Bosnia Herzegovina" },
  SRawEntry{ 0xE1, 0x08, "BUL", "bg", "Bulgaria"           },
  SRawEntry{ 0xE3, 0x0C, "HRV", "hr", "Croatia"            },
  SRawEntry{ 0xE1, 0x02, "CYP", "cy", "Cyprus"             },
  SRawEntry{ 0xE2, 0x02, "CZE", "cz", "Czech Republic"     },
  SRawEntry{ 0xE1, 0x09, "DNK", "dk", "Denmark"            }, // E1, 9: shared with Faroe (same key per standard); Denmark wins
  SRawEntry{ 0xE1, 0x09, "DNK", "fo", "Faroe"              }, // duplicate key (E1, 9): both use ITU code DNK per standard
  SRawEntry{ 0xE0, 0x0F, "EGY", "eg", "Egypt"              },
  SRawEntry{ 0xE4, 0x02, "EST", "ee", "Estonia"            },
  SRawEntry{ 0xE1, 0x06, "FNL", "fi", "Finland"            },
  SRawEntry{ 0xE1, 0x0F, "F",   "fr", "France"             },
  SRawEntry{ 0xE4, 0x0C, "GEO", "ge", "Georgia"            },
  SRawEntry{ 0xE0, 0x0D, "D",   "de", "Germany"            }, // E0, D per standard (ITU code is "D", not "DE")
  SRawEntry{ 0xE0, 0x01, "D",   "de", "Germany"            }, // E0, 1 per standard (second country-id for Germany)
  SRawEntry{ 0xE1, 0x0A, "GIB", "gi", "Gibraltar"          },
  SRawEntry{ 0xE1, 0x01, "GRC", "gr", "Greece"             },
  SRawEntry{ 0xE0, 0x0B, "HNG", "hu", "Hungary"            },
  SRawEntry{ 0xE2, 0x0A, "ISL", "is", "Iceland"            },
  SRawEntry{ 0xE1, 0x0B, "IRQ", "iq", "Iraq"               },
  SRawEntry{ 0xE3, 0x02, "IRL", "ie", "Ireland"            },
  SRawEntry{ 0xE0, 0x04, "ISR", "il", "Israel"             },
  SRawEntry{ 0xE0, 0x05, "I",   "it", "Italy"              },
  SRawEntry{ 0xE1, 0x05, "JOR", "jo", "Jordan"             },
  SRawEntry{ 0xE3, 0x0D, "KAZ", "kz", "Kazakhstan"         },
  SRawEntry{ 0xE4, 0x07, "---", "xk", "Kosovo"             },
  SRawEntry{ 0xE5, 0x03, "KGZ", "kg", "Kyrgyzstan"         }, // standard: E5, 3 (was wrongly 0xE4 — false dup with Macedonia)
  SRawEntry{ 0xE3, 0x09, "LVA", "lv", "Latvia"             },
  SRawEntry{ 0xE3, 0x0A, "LBN", "lb", "Lebanon"            },
  SRawEntry{ 0xE1, 0x0D, "LBY", "ly", "Libya"              },
  SRawEntry{ 0xE2, 0x09, "LIE", "li", "Liechtenstein"      },
  SRawEntry{ 0xE2, 0x0C, "LTU", "lt", "Lithuania"          }, // standard: E2, C (was missing entirely)
  SRawEntry{ 0xE1, 0x07, "LUX", "lu", "Luxembourg"         },
  SRawEntry{ 0xE4, 0x03, "MKD", "mk", "Macedonia"          }, // standard: E4, 3 (unique key after Kyrgyzstan corrected to E5)
  SRawEntry{ 0xE0, 0x0C, "MLT", "mt", "Malta"              },
  SRawEntry{ 0xE4, 0x01, "MDA", "md", "Moldova"            },
  SRawEntry{ 0xE2, 0x0B, "MCO", "mc", "Monaco"             },
  SRawEntry{ 0xE3, 0x01, "MNE", "me", "Montenegro"         },
  SRawEntry{ 0xE2, 0x01, "MRC", "ma", "Morocco"            },
  SRawEntry{ 0xE3, 0x08, "HOL", "nl", "Netherlands"        }, // ITU code is "HOL" (was "NL" which is ISO 3166-1)
  SRawEntry{ 0xE2, 0x0F, "NOR", "no", "Norway"             },
  SRawEntry{ 0xE0, 0x08, "---", "ps", "Palestine"          },
  SRawEntry{ 0xE2, 0x03, "POL", "pl", "Poland"             },
  SRawEntry{ 0xE4, 0x08, "POR", "pt", "Portugal"           }, // E4, 8: shared with Azores and Madeira per standard; Portugal wins
  SRawEntry{ 0xE4, 0x08, "AZR", "pt", "Azores"             }, // duplicate key (E4, 8): standard: E4, 8 (was wrongly 0xE0/0x0B)
  SRawEntry{ 0xE4, 0x08, "MDR", "pt", "Madeira"            }, // duplicate key (E4, 8): standard: E4, 8 (was wrongly 0xE2/0x08)
  SRawEntry{ 0xE1, 0x0E, "ROU", "ro", "Romania"            },
  SRawEntry{ 0xE0, 0x07, "RUS", "ru", "Russian Federation" },
  SRawEntry{ 0xE1, 0x03, "SM",  "sm", "San Marino"         }, // ITU code is "SM" (was "SM " with trailing space)
  SRawEntry{ 0xE2, 0x0D, "SRB", "rs", "Serbia"             },
  SRawEntry{ 0xE2, 0x05, "SVK", "sk", "Slovakia"           },
  SRawEntry{ 0xE4, 0x09, "SVN", "si", "Slovenia"           },
  SRawEntry{ 0xE2, 0x0E, "E",   "es", "Spain"              }, // E2, E: shared with Canary Islands per standard; Spain wins
  SRawEntry{ 0xE2, 0x0E, "CNR", "es", "Canary Islands"     }, // duplicate key (E2, E): standard: E2, E (was wrongly 0xE0/0x0E)
  SRawEntry{ 0xE3, 0x0E, "S",   "se", "Sweden"             },
  SRawEntry{ 0xE1, 0x04, "SUI", "ch", "Switzerland"        },
  SRawEntry{ 0xE2, 0x06, "SYR", "sy", "Syria"              },
  SRawEntry{ 0xE3, 0x05, "TJK", "tj", "Tajikistan"         },
  SRawEntry{ 0xE2, 0x07, "TUN", "tn", "Tunisia"            }, // was "Tunesia" (typo)
  SRawEntry{ 0xE3, 0x03, "TUR", "tr", "Turkey"             },
  SRawEntry{ 0xE4, 0x0E, "TKM", "tm", "Turkmenistan"       },
  SRawEntry{ 0xE4, 0x06, "UKR", "ua", "Ukraine"            },
  SRawEntry{ 0xE1, 0x0C, "G",   "gb", "United Kingdom"     }, // ITU code is "G" (was "GB" which is ISO 3166-1)
  SRawEntry{ 0xE4, 0x0B, "UZB", "uz", "Uzbekistan"         },
  SRawEntry{ 0xE2, 0x04, "CVA", "va", "Vatican"            },


  // Table 4: ITU Region 1 (African broadcasting area)
  // NOTE: Algeria (E0,2), Canary Islands (E2,E), Egypt (E0,F), Libya (E1,D), Morocco (E2,1), Tunisia (E2,7)
  // share keys with Table 3 — Table 3 entries win via map::insert semantics.
  SRawEntry{ 0xD1, 0x0A, "ASC", "sh", "Ascension Island"        },
  SRawEntry{ 0xD0, 0x06, "AGL", "ao", "Angola"                  },
  SRawEntry{ 0xE0, 0x02, "ALG", "dz", "Algeria"                 }, // duplicate key (E0,2): already in Table 3; Table 3 wins
  SRawEntry{ 0xD1, 0x09, "BDI", "bi", "Burundi"                 },
  SRawEntry{ 0xD0, 0x0E, "BEN", "bj", "Benin"                   },
  SRawEntry{ 0xD0, 0x0B, "BFA", "bf", "Burkina Faso"            },
  SRawEntry{ 0xD1, 0x0B, "BOT", "bw", "Botswana"                },
  SRawEntry{ 0xD0, 0x01, "CME", "cm", "Cameroon"                },
  SRawEntry{ 0xE2, 0x0E, "CNR", "es", "Canary Islands"          }, // duplicate key (E2,E): already in Table 3; Table 3 wins
  SRawEntry{ 0xD0, 0x02, "CAF", "cf", "Central African Republic"},
  SRawEntry{ 0xD2, 0x09, "TCD", "td", "Chad"                    },
  SRawEntry{ 0xD0, 0x0C, "COG", "cg", "Congo"                   },
  SRawEntry{ 0xD1, 0x0C, "COM", "km", "Comoros"                 },
  SRawEntry{ 0xD1, 0x06, "CPV", "cv", "Cape Verde"              },
  SRawEntry{ 0xD2, 0x0C, "CTI", "ci", "Cote d'Ivoire"           },
  SRawEntry{ 0xD0, 0x03, "DJI", "dj", "Djibouti"                },
  SRawEntry{ 0xE0, 0x0F, "EGY", "eg", "Egypt"                   }, // duplicate key (E0,F): already in Table 3; Table 3 wins
  SRawEntry{ 0xD1, 0x0E, "ETH", "et", "Ethiopia"                },
  SRawEntry{ 0xD0, 0x08, "GAB", "ga", "Gabon"                   },
  SRawEntry{ 0xD1, 0x03, "GHA", "gh", "Ghana"                   },
  SRawEntry{ 0xD1, 0x08, "GMB", "gm", "Gambia"                  },
  SRawEntry{ 0xD2, 0x0A, "GNB", "gw", "Guinea-Bissau"           },
  SRawEntry{ 0xD0, 0x07, "GNE", "gq", "Equatorial Guinea"       },
  SRawEntry{ 0xD0, 0x09, "GUI", "gn", "Republic of Guinea"      },
  SRawEntry{ 0xD2, 0x06, "KEN", "ke", "Kenya"                   },
  SRawEntry{ 0xD1, 0x02, "LBR", "lr", "Liberia"                 },
  SRawEntry{ 0xE1, 0x0D, "LBY", "ly", "Libya"                   }, // duplicate key (E1,D): already in Table 3; Table 3 wins
  SRawEntry{ 0xD3, 0x06, "LSO", "ls", "Lesotho"                 },
  SRawEntry{ 0xD3, 0x0A, "MAU", "mu", "Mauritius"               },
  SRawEntry{ 0xD0, 0x04, "MDG", "mg", "Madagascar"              },
  SRawEntry{ 0xD0, 0x0F, "MWI", "mw", "Malawi"                  },
  SRawEntry{ 0xD0, 0x05, "MLI", "ml", "Mali"                    },
  SRawEntry{ 0xE2, 0x01, "MRC", "ma", "Morocco"                 }, // duplicate key (E2,1): already in Table 3; Table 3 wins
  SRawEntry{ 0xD1, 0x04, "MTN", "mr", "Mauritania"              },
  SRawEntry{ 0xD2, 0x03, "MOZ", "mz", "Mozambique"              },
  SRawEntry{ 0xD2, 0x08, "NGR", "ne", "Niger"                   },
  SRawEntry{ 0xD1, 0x0F, "NIG", "ng", "Nigeria"                 },
  SRawEntry{ 0xD1, 0x01, "NMB", "na", "Namibia"                 },
  SRawEntry{ 0xD3, 0x05, "RRW", "rw", "Rwanda"                  },
  SRawEntry{ 0xD1, 0x05, "STP", "st", "Sao Tome and Principe"   },
  SRawEntry{ 0xD3, 0x08, "SEY", "sc", "Seychelles"              },
  SRawEntry{ 0xD1, 0x07, "SEN", "sn", "Senegal"                 },
  SRawEntry{ 0xD2, 0x01, "SRL", "sl", "Sierra Leone"            },
  SRawEntry{ 0xD2, 0x07, "SOM", "so", "Somalia"                 },
  SRawEntry{ 0xD0, 0x0A, "AFS", "za", "South Africa"            },
  SRawEntry{ 0xD3, 0x0C, "SDN", "sd", "Sudan"                   },
  SRawEntry{ 0xD2, 0x05, "SWZ", "sz", "Swaziland"               },
  SRawEntry{ 0xD0, 0x0D, "TGO", "tg", "Togo"                    },
  SRawEntry{ 0xE2, 0x07, "TUN", "tn", "Tunisia"                 }, // duplicate key (E2,7): already in Table 3; Table 3 wins
  SRawEntry{ 0xD1, 0x0D, "TZA", "tz", "Tanzania"                },
  SRawEntry{ 0xD2, 0x04, "UGA", "ug", "Uganda"                  },
  SRawEntry{ 0xD3, 0x03, "AOE", "eh", "Western Sahara"          },
  SRawEntry{ 0xD2, 0x0B, "ZAI", "cd", "Zaire"                   },
  SRawEntry{ 0xD2, 0x0E, "ZMB", "zm", "Zambia"                  },
  SRawEntry{ 0xD2, 0x0D, "ZAN", "tz", "Zanzibar"                },
  SRawEntry{ 0xD2, 0x02, "ZWE", "zw", "Zimbabwe"                },

  // Table 5: is not (more) defined

  // Table 6: ITU Region 2 (North and South Americas)
  // NOTE: Brazil, Canada, Mexico each span multiple ECC/CId pairs per the standard.
  // Puerto Rico (A0), USA (A0) and Virgin Islands USA (A0) share identical ECC+CId sets;
  // Puerto Rico (listed first) wins all A0 keys via map::insert semantics.
  SRawEntry{ 0xA2, 0x01, "AIA", "ai", "Anguilla"                },
  SRawEntry{ 0xA2, 0x02, "ATG", "ag", "Antigua and Barbuda"     },
  SRawEntry{ 0xA2, 0x0A, "ARG", "ar", "Argentina"               },
  SRawEntry{ 0xA4, 0x03, "ABW", "aw", "Aruba"                   },
  SRawEntry{ 0xA2, 0x0F, "BAH", "bs", "Bahamas"                 },
  SRawEntry{ 0xA2, 0x05, "BRB", "bb", "Barbados"                },
  SRawEntry{ 0xA2, 0x06, "BLZ", "bz", "Belize"                  },
  SRawEntry{ 0xA2, 0x0C, "BER", "bm", "Bermuda"                 },
  SRawEntry{ 0xA3, 0x01, "BOL", "bo", "Bolivia"                 },
  SRawEntry{ 0xA2, 0x0B, "B",   "br", "Brazil"                  }, // standard: A2,B and A6,3/C/D
  SRawEntry{ 0xA6, 0x03, "B",   "br", "Brazil"                  },
  SRawEntry{ 0xA6, 0x0C, "B",   "br", "Brazil"                  },
  SRawEntry{ 0xA6, 0x0D, "B",   "br", "Brazil"                  },
  SRawEntry{ 0xA1, 0x0B, "CAN", "ca", "Canada"                  }, // standard: A1,B/C/D/E
  SRawEntry{ 0xA1, 0x0C, "CAN", "ca", "Canada"                  },
  SRawEntry{ 0xA1, 0x0D, "CAN", "ca", "Canada"                  },
  SRawEntry{ 0xA1, 0x0E, "CAN", "ca", "Canada"                  },
  SRawEntry{ 0xA2, 0x07, "CYM", "ky", "Cayman Islands"          },
  SRawEntry{ 0xA3, 0x0C, "CHL", "cl", "Chile"                   },
  SRawEntry{ 0xA3, 0x02, "CLM", "co", "Colombia"                },
  SRawEntry{ 0xA2, 0x08, "CTR", "cr", "Costa Rica"              },
  SRawEntry{ 0xA2, 0x09, "CUB", "cu", "Cuba"                    },
  SRawEntry{ 0xA3, 0x0A, "DMA", "dm", "Dominica"                },
  SRawEntry{ 0xA3, 0x0B, "DOM", "do", "Dominican Republic"      },
  SRawEntry{ 0xA2, 0x03, "EQA", "ec", "Ecuador"                 },
  SRawEntry{ 0xA4, 0x0C, "SLV", "sv", "El Salvador"             },
  SRawEntry{ 0xA2, 0x04, "FLK", "fk", "Falkland Islands"        },
  SRawEntry{ 0xA1, 0x0F, "GRL", "gl", "Greenland"               },
  SRawEntry{ 0xA3, 0x0D, "GRD", "gd", "Grenada"                 },
  SRawEntry{ 0xA2, 0x0E, "GDL", "gp", "Guadeloupe"              },
  SRawEntry{ 0xA4, 0x01, "GTM", "gt", "Guatemala"               },
  SRawEntry{ 0xA3, 0x0F, "GUY", "gy", "Guyana"                  },
  SRawEntry{ 0xA4, 0x0D, "HTI", "ht", "Haiti"                   },
  SRawEntry{ 0xA4, 0x02, "HND", "hn", "Honduras"                },
  SRawEntry{ 0xA3, 0x03, "JMC", "jm", "Jamaica"                 },
  SRawEntry{ 0xA3, 0x04, "MRT", "mq", "Martinique"              },
  SRawEntry{ 0xA5, 0x0B, "MEX", "mx", "Mexico"                  }, // standard: A5,B/D/E/F
  SRawEntry{ 0xA5, 0x0D, "MEX", "mx", "Mexico"                  },
  SRawEntry{ 0xA5, 0x0E, "MEX", "mx", "Mexico"                  },
  SRawEntry{ 0xA5, 0x0F, "MEX", "mx", "Mexico"                  },
  SRawEntry{ 0xA4, 0x05, "MSR", "ms", "Montserrat"              },
  SRawEntry{ 0xA2, 0x0D, "ATN", "",   "Netherlands Antilles"    },
  SRawEntry{ 0xA3, 0x07, "NCG", "ni", "Nicaragua"               },
  SRawEntry{ 0xA3, 0x09, "PNR", "pa", "Panama"                  },
  SRawEntry{ 0xA3, 0x06, "PRG", "py", "Paraguay"                },
  SRawEntry{ 0xA4, 0x07, "PRU", "pe", "Peru"                    },
  SRawEntry{ 0xA0, 0x01, "PTR", "pr", "Puerto Rico"             }, // standard: A0,1-9/A/B/D/E (shared with USA and VIR; PTR wins)
  SRawEntry{ 0xA0, 0x02, "PTR", "pr", "Puerto Rico"             },
  SRawEntry{ 0xA0, 0x03, "PTR", "pr", "Puerto Rico"             },
  SRawEntry{ 0xA0, 0x04, "PTR", "pr", "Puerto Rico"             },
  SRawEntry{ 0xA0, 0x05, "PTR", "pr", "Puerto Rico"             },
  SRawEntry{ 0xA0, 0x06, "PTR", "pr", "Puerto Rico"             },
  SRawEntry{ 0xA0, 0x07, "PTR", "pr", "Puerto Rico"             },
  SRawEntry{ 0xA0, 0x08, "PTR", "pr", "Puerto Rico"             },
  SRawEntry{ 0xA0, 0x09, "PTR", "pr", "Puerto Rico"             },
  SRawEntry{ 0xA0, 0x0A, "PTR", "pr", "Puerto Rico"             },
  SRawEntry{ 0xA0, 0x0B, "PTR", "pr", "Puerto Rico"             },
  SRawEntry{ 0xA0, 0x0D, "PTR", "pr", "Puerto Rico"             },
  SRawEntry{ 0xA0, 0x0E, "PTR", "pr", "Puerto Rico"             },
  SRawEntry{ 0xA4, 0x0A, "SCN", "kn", "St. Kitts"               },
  SRawEntry{ 0xA4, 0x0B, "LCA", "lc", "St. Lucia"               },
  SRawEntry{ 0xA6, 0x0F, "SPM", "pm", "St. Pierre and Miquelon" },
  SRawEntry{ 0xA5, 0x0C, "VCT", "vc", "St. Vincent"             },
  SRawEntry{ 0xA4, 0x08, "SUR", "sr", "Suriname"                },
  SRawEntry{ 0xA4, 0x06, "TRD", "tt", "Trinidad and Tobago"     },
  SRawEntry{ 0xA3, 0x0E, "TCA", "tc", "Turks and Caicos Islands"},
  SRawEntry{ 0xA0, 0x01, "USA", "us", "United States of America"}, // duplicate keys (A0,1-9/A/B/D/E): Puerto Rico wins
  SRawEntry{ 0xA0, 0x02, "USA", "us", "United States of America"},
  SRawEntry{ 0xA0, 0x03, "USA", "us", "United States of America"},
  SRawEntry{ 0xA0, 0x04, "USA", "us", "United States of America"},
  SRawEntry{ 0xA0, 0x05, "USA", "us", "United States of America"},
  SRawEntry{ 0xA0, 0x06, "USA", "us", "United States of America"},
  SRawEntry{ 0xA0, 0x07, "USA", "us", "United States of America"},
  SRawEntry{ 0xA0, 0x08, "USA", "us", "United States of America"},
  SRawEntry{ 0xA0, 0x09, "USA", "us", "United States of America"},
  SRawEntry{ 0xA0, 0x0A, "USA", "us", "United States of America"},
  SRawEntry{ 0xA0, 0x0B, "USA", "us", "United States of America"},
  SRawEntry{ 0xA0, 0x0D, "USA", "us", "United States of America"},
  SRawEntry{ 0xA0, 0x0E, "USA", "us", "United States of America"},
  SRawEntry{ 0xA4, 0x09, "URG", "uy", "Uruguay"                 },
  SRawEntry{ 0xA4, 0x0E, "VEN", "ve", "Venezuela"               },
  SRawEntry{ 0xA5, 0x0F, "VRG", "vg", "Virgin Islands (British)" }, // duplicate key (A5,F): Mexico wins
  SRawEntry{ 0xA0, 0x01, "VIR", "vi", "Virgin Islands (USA)"    }, // duplicate keys (A0,1-9/A/B/D/E): Puerto Rico wins
  SRawEntry{ 0xA0, 0x02, "VIR", "vi", "Virgin Islands (USA)"    },
  SRawEntry{ 0xA0, 0x03, "VIR", "vi", "Virgin Islands (USA)"    },
  SRawEntry{ 0xA0, 0x04, "VIR", "vi", "Virgin Islands (USA)"    },
  SRawEntry{ 0xA0, 0x05, "VIR", "vi", "Virgin Islands (USA)"    },
  SRawEntry{ 0xA0, 0x06, "VIR", "vi", "Virgin Islands (USA)"    },
  SRawEntry{ 0xA0, 0x07, "VIR", "vi", "Virgin Islands (USA)"    },
  SRawEntry{ 0xA0, 0x08, "VIR", "vi", "Virgin Islands (USA)"    },
  SRawEntry{ 0xA0, 0x09, "VIR", "vi", "Virgin Islands (USA)"    },
  SRawEntry{ 0xA0, 0x0A, "VIR", "vi", "Virgin Islands (USA)"    },
  SRawEntry{ 0xA0, 0x0B, "VIR", "vi", "Virgin Islands (USA)"    },
  SRawEntry{ 0xA0, 0x0D, "VIR", "vi", "Virgin Islands (USA)"    },
  SRawEntry{ 0xA0, 0x0E, "VIR", "vi", "Virgin Islands (USA)"    },

  // Table 7: ITU Region 3 (Asia and Pacific)
  SRawEntry{ 0xF0, 0x0A, "AFG", "af", "Afghanistan"          },
  SRawEntry{ 0xF0, 0x09, "ARS", "sa", "Saudi Arabia"         },
  SRawEntry{ 0xF0, 0x01, "acc", "au", "Australia"            }, // capital cities (commercial and community) — was "AU" (wrong)
  SRawEntry{ 0xF0, 0x02, "arn", "au", "Australia"            }, // regional New South Wales and ACT
  SRawEntry{ 0xF0, 0x03, "acn", "au", "Australia"            }, // capital cities (national broadcasters)
  SRawEntry{ 0xF0, 0x04, "arq", "au", "Australia"            }, // regional Queensland
  SRawEntry{ 0xF0, 0x05, "arc", "au", "Australia"            }, // regional South Australia and Northern Territory
  SRawEntry{ 0xF0, 0x06, "arw", "au", "Australia"            }, // regional Western Australia
  SRawEntry{ 0xF0, 0x07, "arv", "au", "Australia"            }, // regional Victoria and Tasmania — was duplicate (F0, 6, "arc") (wrong)
  SRawEntry{ 0xF0, 0x08, "arf", "au", "Australia"            }, // regional (future) — was missing
  SRawEntry{ 0xF0, 0x0E, "BHR", "bh", "Bahrain"              },
  SRawEntry{ 0xF1, 0x03, "BGD", "bd", "Bangladesh"           },
  SRawEntry{ 0xF1, 0x02, "BTN", "bt", "Bhutan"               },
  SRawEntry{ 0xF0, 0x0B, "BRM", "mm", "Myanmar (Burma)"      },
  SRawEntry{ 0xF1, 0x0B, "BRU", "bn", "Brunei Darussalam"    },
  SRawEntry{ 0xF2, 0x03, "CBG", "kh", "Cambodia"             },
  SRawEntry{ 0xF0, 0x0C, "CHN", "cn", "China"                },
  SRawEntry{ 0xF1, 0x0C, "CLN", "lk", "Sri Lanka"            },
  SRawEntry{ 0xF1, 0x05, "FJI", "fj", "Fiji"                 },
  SRawEntry{ 0xF1, 0x0F, "HKG", "hk", "Hong Kong"            },
  SRawEntry{ 0xF2, 0x05, "IND", "in", "India"                },
  SRawEntry{ 0xF2, 0x0C, "INS", "id", "Indonesia"            },
  SRawEntry{ 0xF1, 0x08, "IRN", "ir", "Iran"                 },
  SRawEntry{ 0xE1, 0x0B, "IRQ", "iq", "Iraq"                 }, // duplicate key (E1,B): already in Table 3; Table 3 wins
  SRawEntry{ 0xF2, 0x09, "J",   "jp", "Japan"                },
  SRawEntry{ 0xF1, 0x01, "KIR", "ki", "Kiribati"             },
  SRawEntry{ 0xF0, 0x0D, "KRE", "kp", "Korea (North)"        },
  SRawEntry{ 0xF1, 0x0E, "KOR", "kr", "Korea (South)"        },
  SRawEntry{ 0xF2, 0x01, "KWT", "kw", "Kuwait"               },
  SRawEntry{ 0xF3, 0x01, "LAO", "la", "Laos"                 },
  SRawEntry{ 0xF2, 0x06, "MAC", "mo", "Macau"                },
  SRawEntry{ 0xF0, 0x0F, "MLA", "my", "Malaysia"             },
  SRawEntry{ 0xF2, 0x0B, "MLD", "mv", "Maldives"             },
  SRawEntry{ 0xF3, 0x0E, "FSM", "fm", "Micronesia"           },
  SRawEntry{ 0xF3, 0x0F, "MNG", "mn", "Mongolia"             },
  SRawEntry{ 0xF1, 0x07, "NRU", "nr", "Nauru"                },
  SRawEntry{ 0xF2, 0x0E, "NPL", "np", "Nepal"                },
  SRawEntry{ 0xF1, 0x09, "NZL", "nz", "New Zealand"          },
  SRawEntry{ 0xF1, 0x06, "OMA", "om", "Oman"                 },
  SRawEntry{ 0xF1, 0x04, "PAK", "pk", "Pakistan"             },
  SRawEntry{ 0xF3, 0x09, "PNG", "pg", "Papua New Guinea"     },
  SRawEntry{ 0xF2, 0x08, "PHL", "ph", "Philippines"          },
  SRawEntry{ 0xF2, 0x02, "QAT", "qa", "Qatar"                },
  SRawEntry{ 0xF1, 0x0A, "SLM", "sb", "Solomon Islands"      },
  SRawEntry{ 0xF2, 0x04, "SMO", "ws", "Western Samoa"        },
  SRawEntry{ 0xF2, 0x0A, "SNG", "sg", "Singapore"            },
  SRawEntry{ 0xF1, 0x0D, "---", "tw", "Taiwan"               }, // no ITU code per standard
  SRawEntry{ 0xF3, 0x02, "THA", "th", "Thailand"             },
  SRawEntry{ 0xF3, 0x03, "TON", "to", "Tonga"                },
  SRawEntry{ 0xF2, 0x0D, "UAE", "ae", "United Arab Emirates" },
  SRawEntry{ 0xF2, 0x07, "VTN", "vn", "Vietnam"              },
  SRawEntry{ 0xF2, 0x0F, "VUT", "vu", "Vanuatu"              },
  SRawEntry{ 0xF3, 0x0B, "YEM", "ye", "Yemen"                },
};


ItuTables::ItuTables()
{
  qDebug() << "Initializing ITU tables with" << cTable3to7.size() << "entries";
  for (const auto& te : cTable3to7)
  {
    const u16 key = (static_cast<u16>(te.ecc) << 8) | static_cast<u16>(te.countryId);
    mItuMap.insert({ key, { te.ITU_Code, te.ISO_Code, te.Country } }); // insert keeps first on duplicate key
  }
  qDebug() << "ITU tables initialization complete with" << mItuMap.size() << "unique entries";
}

const ItuTables::SItuEntry& ItuTables::find_ITU_entry(const u8 iEcc, const u8 iCountryId) const
{
  const auto it = mItuMap.find((static_cast<u16>(iEcc) << 8) | static_cast<u16>(iCountryId));
  if (it != mItuMap.end())
  {
    return it->second;
  }

  static SItuEntry failStruct;
  static std::array<char, 32> failStr;
  // snprintf(failStr.data(), failStr.size(), "ECC %02X|CId %02X", iEcc, iCountryId);
  snprintf(failStr.data(), failStr.size(), "---");
  failStruct.ITU_Code = failStr.data();
  failStruct.ISO_Code = "";
  failStruct.Country = failStr.data();

  return failStruct;
}

const ItuTables::SItuEntry* ItuTables::find_ITU_entry_from_text(const QString& iItuText) const
{
  // format is "<ITU code>(<ECC hex>/<country id hex>)", see DabRadio::_check_for_itu_code()
  static const QRegularExpression re(QSL(R"(\(([0-9a-fA-F]{2})/([0-9a-fA-F])\)$)"));
  const QRegularExpressionMatch match = re.match(iItuText);

  if (!match.hasMatch())
  {
    return nullptr;
  }

  const u16 key = (static_cast<u16>(match.captured(1).toUShort(nullptr, 16)) << 8) | match.captured(2).toUShort(nullptr, 16);
  const auto it = mItuMap.find(key);
  return (it != mItuMap.end() ? &it->second : nullptr);
}

QString ItuTables::get_flag_file_name(const char* const iIsoCode)
{
  if (iIsoCode == nullptr || iIsoCode[0] == '\0')
  {
    return {};
  }

  return QSL(":/res/flags/%1.png").arg(QString::fromLatin1(iIsoCode));
}
