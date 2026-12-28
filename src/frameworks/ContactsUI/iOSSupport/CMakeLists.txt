project(ContactsUI_iOSSupport)

# The Mac Catalyst ContactsUI, with the classes and names that exist only there.
darling_iossupport_twin(ContactsUI
    SOURCES
        ContactsUIUIKit.m
    DEPENDENCIES
        system
        objc
        Foundation
        AppKit
        Contacts
        AddressBook
)
