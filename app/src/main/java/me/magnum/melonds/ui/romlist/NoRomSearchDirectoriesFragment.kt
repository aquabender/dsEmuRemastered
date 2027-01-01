package me.magnum.melonds.ui.romlist

import android.content.Intent
import android.content.pm.ApplicationInfo
import android.content.pm.PackageManager
import android.graphics.Color
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.provider.Settings
import android.view.LayoutInflater
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.LinearLayout
import androidx.core.view.updateLayoutParams
import androidx.fragment.app.Fragment
import androidx.fragment.app.activityViewModels
import dagger.hilt.android.AndroidEntryPoint
import me.magnum.melonds.R
import me.magnum.melonds.common.Permission
import me.magnum.melonds.common.contracts.DirectoryPickerContract
import me.magnum.melonds.databinding.FragmentNoDirectoriesBinding
import me.magnum.melonds.profiles.TwinUi
import me.magnum.melonds.ui.menu.Backdrop

@AndroidEntryPoint
class NoRomSearchDirectoriesFragment : Fragment() {
    companion object {
        fun newInstance(): NoRomSearchDirectoriesFragment {
            return NoRomSearchDirectoriesFragment()
        }

        private val DOCUMENT_PICKER_PACKAGES = listOf(
            "com.google.android.documentsui",
            "com.android.documentsui",
        )
    }

    private lateinit var binding: FragmentNoDirectoriesBinding
    private val romListViewModel: RomListViewModel by activityViewModels()

    override fun onCreateView(inflater: LayoutInflater, container: ViewGroup?, savedInstanceState: Bundle?): View {
        binding = FragmentNoDirectoriesBinding.inflate(inflater, container, false)
        return binding.root
    }

    override fun onViewCreated(view: View, savedInstanceState: Bundle?) {
        super.onViewCreated(view, savedInstanceState)
        with(TwinUi(requireContext())) {
            binding.root.background = Backdrop(this)
            (binding.textRomSearchDirectoryInfo.parent as LinearLayout).apply {
                background = sheet()
                setPadding(dp(24), dp(28), dp(24), dp(28))
                updateLayoutParams<FrameLayout.LayoutParams> { dp(24).let { setMargins(it, it, it, it) } }
                addView(button("Settings") { (requireActivity() as RomListActivity).openSettings() },
                    LinearLayout.LayoutParams(-2, -2).apply { topMargin = dp(12) })
            }
            binding.textRomSearchDirectoryInfo.typeface = medium
            binding.buttonAction.typeface = strong
            binding.textRomSearchDirectoryInfo.setTextColor(ink)
            binding.buttonAction.background = ripple(raised(primary = true))
            binding.buttonAction.foreground = ring()
            binding.buttonAction.setTextColor(onAccent)
            // Otherwise the pad would begin at the bar above.
            if (Build.VERSION.SDK_INT >= 26) binding.buttonAction.isFocusedByDefault = true
        }

        val packageManager = requireActivity().packageManager
        val directoryPickerContract = DirectoryPickerContract(Permission.READ_WRITE)
        val directoryPickerIntent = directoryPickerContract.createIntent(requireContext(), null)
        val directoryPickerComponent = packageManager.resolveActivity(directoryPickerIntent, PackageManager.MATCH_DEFAULT_ONLY)

        if (directoryPickerComponent == null) {
            val disabledFilePicker = findDisabledFilePicker()
            if (disabledFilePicker != null) {
                binding.textRomSearchDirectoryInfo.text = getString(R.string.system_file_picker_not_enabled)
                binding.buttonAction.apply {
                    text = getString(R.string.file_picker_settings)
                    visibility = View.VISIBLE
                    setOnClickListener {
                        val intent = Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS)
                        intent.data = Uri.fromParts("package", disabledFilePicker.packageName, null)
                        startActivity(intent)
                    }
                }
            } else {
                binding.textRomSearchDirectoryInfo.text = getString(R.string.system_file_picker_not_found)
                binding.buttonAction.visibility = View.GONE
            }
        } else {
            val romPickerLauncher = registerForActivityResult(directoryPickerContract) {
                if (it != null) {
                    romListViewModel.addRomSearchDirectory(it)
                }
            }

            binding.textRomSearchDirectoryInfo.text = getString(R.string.no_rom_search_directory_specified)
            binding.buttonAction.apply {
                text = getString(R.string.set_rom_directory)
                visibility = View.VISIBLE
                setOnClickListener {
                    romPickerLauncher.launch(null)
                }
            }
        }
    }

    private fun findDisabledFilePicker(): ApplicationInfo? {
        DOCUMENT_PICKER_PACKAGES.forEach {
            try {
                val appInfo = requireActivity().packageManager.getApplicationInfo(it, 0)
                if (!appInfo.enabled) {
                    return appInfo
                }
            } catch (e: PackageManager.NameNotFoundException) {
                // Ignore
            }
        }
        return null
    }
}