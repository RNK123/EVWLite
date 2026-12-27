-keepattributes *Annotation*,InnerClasses,Signature,EnclosingMethod
-keepclassmembers class * {
    @android.webkit.JavascriptInterface <methods>;
}

# kotlinx.serialization
-keep class com.evwlite.app.model.** { *; }
-keepclassmembers class com.evwlite.app.model.** {
    public static final ** Companion;
}
-keepclassmembers class com.evwlite.app.model.**$$serializer {
    public static final ** INSTANCE;
    public static final **[] CHILD_SERIALIZERS;
}
-if @kotlinx.serialization.Serializable class **
-keep,includedescriptorclasses class <1>$$serializer { *; }
