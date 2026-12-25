package me.magnum.melonds.profiles

/** Only this original ARM9 build implements the one-frame camera handshake. */
object HorizonCamera {
    const val ID = "prism-horizon-v1"
    val game = GameKey("TLWE", "E", 0, "116884c75cf3c23593f0a325687c6b27ba892b296bc8a0f8d3ffdd103c65ee94")

    fun enabled(profile: GameProfile) = profile.game == game && profile.cameraRule == ID
}
