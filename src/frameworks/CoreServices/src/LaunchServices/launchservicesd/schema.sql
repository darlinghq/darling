-- An interrupted setup must leave no partially initialized registry.
BEGIN IMMEDIATE;

CREATE TABLE IF NOT EXISTS `globals` (`key` TEXT PRIMARY KEY, `value` TEXT);

CREATE TABLE IF NOT EXISTS `bundle` (
	`id` INTEGER PRIMARY KEY AUTOINCREMENT,
	`path` TEXT NOT NULL,
	`bundle_id` TEXT NOT NULL,
	`checksum` INTEGER NOT NULL,
	'package_type' TEXT,
	'creator' TEXT,
	'signature' TEXT
);
CREATE INDEX IF NOT EXISTS `bundle_id_index` ON `bundle`(`bundle_id`);
CREATE INDEX IF NOT EXISTS `bundle_id_nocase_index` ON `bundle`(`bundle_id` COLLATE NOCASE);
CREATE INDEX IF NOT EXISTS `bundle_path_index` ON `bundle`(`path`);
CREATE INDEX IF NOT EXISTS `bundle_type` ON `bundle`(`package_type`);
CREATE INDEX IF NOT EXISTS `bundle_creator` ON `bundle`(`creator`);
CREATE INDEX IF NOT EXISTS `bundle_signature` ON `bundle`(`signature`);

CREATE TABLE IF NOT EXISTS `uti` (
	`id` INTEGER PRIMARY KEY AUTOINCREMENT,
	`type_identifier` TEXT NOT NULL COLLATE NOCASE, -- UTTypeIdentifier
	`description` TEXT, -- UTTypeDescription
	`bundle` INTEGER,
	FOREIGN KEY(`bundle`) REFERENCES `bundle`(`id`) ON DELETE CASCADE
);
CREATE INDEX IF NOT EXISTS `uti_ident_index` ON `uti`(`type_identifier`);
CREATE INDEX IF NOT EXISTS `uti_bundle_index` ON `uti`(`bundle`);

-- UTTypeConformsTo
CREATE TABLE IF NOT EXISTS `uti_conforms` (
	`id` INTEGER PRIMARY KEY AUTOINCREMENT,
	`uti` INTEGER,
	`conforms_to` TEXT NOT NULL COLLATE NOCASE,
	FOREIGN KEY(`uti`) REFERENCES `uti`(`id`) ON DELETE CASCADE
);
CREATE INDEX IF NOT EXISTS `uti_conforms_index` ON `uti_conforms`(`conforms_to`);
CREATE INDEX IF NOT EXISTS `uti_conforms_uti_index` ON `uti_conforms`(`uti`);

-- UTTypeIconFiles
CREATE TABLE IF NOT EXISTS `uti_icon` (
	`id` INTEGER PRIMARY KEY AUTOINCREMENT,
	`uti` INTEGER,
	`file` TEXT NOT NULL,
	FOREIGN KEY(`uti`) REFERENCES `uti`(`id`) ON DELETE CASCADE
);
CREATE INDEX IF NOT EXISTS `uti_icon_uti_index` ON `uti_icon`(`uti`);

-- UTTypeTagSpecification
CREATE TABLE IF NOT EXISTS `uti_tag` (
	`id` INTEGER PRIMARY KEY AUTOINCREMENT,
	`uti` INTEGER,
	`tag` TEXT NOT NULL,
	`value` TEXT NOT NULL COLLATE NOCASE,
	FOREIGN KEY(`uti`) REFERENCES `uti`(`id`) ON DELETE CASCADE
);
CREATE INDEX IF NOT EXISTS `uti_tag_uti_index` ON `uti_tag`(`uti`);
CREATE INDEX IF NOT EXISTS `uti_tag_index1` ON `uti_tag`(`tag`);
CREATE INDEX IF NOT EXISTS `uti_tag_index2` ON `uti_tag`(`tag`, `value`);

-- https://developer.apple.com/documentation/bundleresources/information_property_list/cfbundledocumenttypes?language=objc

CREATE TABLE IF NOT EXISTS `app_doc` (
	`id` INTEGER PRIMARY KEY AUTOINCREMENT,
	`bundle` INTEGER,
	`icon` TEXT, -- CFBundleTypeIconFile
	`name` TEXT, -- CFBundleTypeName
	`role` TEXT, -- CFBundleTypeRole
	`rank` TEXT, -- LSHandlerRank
	`class` TEXT, -- NSDocumentClass
	`is_package` INTEGER NOT NULL DEFAULT 0, -- LSTypeIsPackage
	FOREIGN KEY(`bundle`) REFERENCES `bundle`(`id`) ON DELETE CASCADE
);
CREATE INDEX IF NOT EXISTS `app_doc_bundle_index` ON `app_doc`(`bundle`);
CREATE INDEX IF NOT EXISTS `app_doc_role_index` ON `app_doc`(`role`);
CREATE INDEX IF NOT EXISTS `app_doc_rank_index` ON `app_doc`(`rank`);

-- LSItemContentTypes
CREATE TABLE IF NOT EXISTS `app_doc_uti` (
	`id` INTEGER PRIMARY KEY AUTOINCREMENT,
	`doc` INTEGER,
	`uti` TEXT,
	FOREIGN KEY(`doc`) REFERENCES `app_doc`(`id`) ON DELETE CASCADE
);
CREATE INDEX IF NOT EXISTS `app_doc_uti_doc_index` ON `app_doc_uti`(`doc`);
CREATE INDEX IF NOT EXISTS `app_doc_uti_index` ON `app_doc_uti`(`uti`);
CREATE INDEX IF NOT EXISTS `app_doc_uti_nocase_index` ON `app_doc_uti`(`uti` COLLATE NOCASE);

-- obsolete CFBundleTypeMIMETypes
CREATE TABLE IF NOT EXISTS `app_doc_mime` (
	`id` INTEGER PRIMARY KEY AUTOINCREMENT,
	`doc` INTEGER,
	`mime` TEXT,
	FOREIGN KEY(`doc`) REFERENCES `app_doc`(`id`) ON DELETE CASCADE
);
CREATE INDEX IF NOT EXISTS `app_doc_mime_doc_index` ON `app_doc_mime`(`doc`);
CREATE INDEX IF NOT EXISTS `app_doc_mime_index` ON `app_doc_mime`(`mime`);

-- obsolete CFBundleTypeOSTypes
CREATE TABLE IF NOT EXISTS `app_doc_ostype` (
	`id` INTEGER PRIMARY KEY AUTOINCREMENT,
	`doc` INTEGER,
	`ostype` TEXT,
	FOREIGN KEY(`doc`) REFERENCES `app_doc`(`id`) ON DELETE CASCADE
);
CREATE INDEX IF NOT EXISTS `app_doc_ostype_doc_index` ON `app_doc_ostype`(`doc`);
CREATE INDEX IF NOT EXISTS `app_doc_ostype_index` ON `app_doc_ostype`(`ostype`);
CREATE INDEX IF NOT EXISTS `app_doc_ostype_nocase_index` ON `app_doc_ostype`(`ostype` COLLATE NOCASE);

-- obsolete CFBundleTypeExtensions
CREATE TABLE IF NOT EXISTS `app_doc_extension` (
	`id` INTEGER PRIMARY KEY AUTOINCREMENT,
	`doc` INTEGER,
	`extension` TEXT,
	FOREIGN KEY(`doc`) REFERENCES `app_doc`(`id`) ON DELETE CASCADE
);
CREATE INDEX IF NOT EXISTS `app_doc_extension_doc_index` ON `app_doc_extension`(`doc`);
CREATE INDEX IF NOT EXISTS `app_doc_extension_index` ON `app_doc_extension`(`extension`);
CREATE INDEX IF NOT EXISTS `app_doc_extension_nocase_index` ON `app_doc_extension`(`extension` COLLATE NOCASE);

-- CFBundleURLTypes
CREATE TABLE IF NOT EXISTS `bundle_url_type` (
	`id` INTEGER PRIMARY KEY AUTOINCREMENT,
	`bundle` INTEGER,
	`role` TEXT NOT NULL,
	`name` TEXT,
	`icon` TEXT,
	FOREIGN KEY(`bundle`) REFERENCES `bundle`(`id`) ON DELETE CASCADE
);
CREATE INDEX IF NOT EXISTS `bundle_url_type_bundle` ON `bundle_url_type`(`bundle`);
CREATE INDEX IF NOT EXISTS `bundle_url_type_role_index` ON `bundle_url_type`(`role`);

-- CFBundleURLSchemes

CREATE TABLE IF NOT EXISTS `bundle_url_type_scheme` (
	`id` INTEGER PRIMARY KEY AUTOINCREMENT,
	`type` INTEGER,
	`scheme` TEXT NOT NULL COLLATE NOCASE,
	FOREIGN KEY(`type`) REFERENCES `bundle_url_type`(`id`) ON DELETE CASCADE
);
CREATE INDEX IF NOT EXISTS `bundle_url_type_scheme_type_index` ON `bundle_url_type_scheme`(`type`);
CREATE INDEX IF NOT EXISTS `bundle_url_type_scheme_scheme_index` ON `bundle_url_type_scheme`(`scheme`);

INSERT OR IGNORE INTO `globals` (`key`, `value`) VALUES ('version', '3');
COMMIT;
